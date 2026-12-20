#include "model_detail.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <span>
#include <stdexcept>
#include <utility>

namespace penta::mp {
namespace {
using Id = std::size_t;
using Edge = std::array<Id,2>;
using Face = std::array<Id,3>;
using Rows = std::vector<Id>;

[[noreturn]] void fail(const std::string& message) { throw std::invalid_argument(message); }

void poll(const Check& check, Id i) {
    if (check && i % 1024 == 0) check();
}

template<class Items>
auto named(const Items& items, const char* kind) {
    using Item = typename Items::value_type;
    std::map<std::string,const Item*> names;
    for (const auto& item : items) {
        if (item.name.empty() || !names.emplace(item.name,&item).second)
            fail(std::string("Empty or duplicate ") + kind + " name '" + item.name + "'.");
    }
    return names;
}

template<class Map>
const auto* findNamed(const Map& names, const std::string& name, const char* kind) {
    const auto it = names.find(name);
    if (it == names.end()) fail(std::string("Unknown ") + kind + " '" + name + "'.");
    return it->second;
}

// Sign relative to sorted vertex IDs. Normalize first so the degeneracy test
// is independent of the mesh length unit.
int orientation(const Mesh& mesh, const std::array<Id,4>& ids) {
    const int d = mesh.dimension;
    std::array<Point,3> edges{};
    double h = 0;
    for (int i=0; i<d; ++i) for (int k=0; k<d; ++k) {
        const double delta = mesh.vertices[ids[i+1]][k] - mesh.vertices[ids[0]][k];
        edges[i][k] = delta;
        h = std::max(h,std::abs(delta));
    }
    if (!(h > 0 && std::isfinite(h))) fail("Degenerate or unrepresentable mesh cell.");
    for (auto& e : edges) for (auto& x : e) x /= h;
    const auto& [u,v,w] = edges;
    const double xy = u[0]*v[1] - u[1]*v[0];
    const double det = d == 2 ? xy : xy*w[2] + (u[1]*v[2]-u[2]*v[1])*w[0]
                                             + (u[2]*v[0]-u[0]*v[2])*w[1];
    if (std::abs(det) <= 64*std::numeric_limits<double>::epsilon())
        fail("Degenerate or ill-conditioned mesh cell.");
    return det > 0 ? 1 : -1;
}

void validateMesh(const Mesh& mesh, const Check& check) {
    if (mesh.dimension != 2 && mesh.dimension != 3) fail("Use a planar or volume mesh.");
    if (mesh.cells.empty() || mesh.vertices.empty()) fail("Empty mesh.");
    const int d = mesh.dimension;
    std::set<Point> points;
    for (Id i=0; i<mesh.vertices.size(); ++i) {
        poll(check,i);
        const auto& p = mesh.vertices[i];
        for (double x : p) if (!std::isfinite(x)) fail("Nonfinite mesh coordinate.");
        if (!points.insert(p).second) fail("Coincident mesh vertices.");
        if (d == 2 && p[2] != 0) fail("A planar mesh requires z=0.");
    }
    std::vector<bool> used(mesh.vertices.size());
    // A single owner stores its orientation, two opposing owners store zero.
    std::map<Face,int> sides;
    for (Id i=0; i<mesh.cells.size(); ++i) {
        poll(check,i);
        const auto& cell = mesh.cells[i];
        if (cell.tag <= 0) fail("Region tags must be positive.");
        auto ids = cell.nodes;
        for (int k=0; k<=d; ++k) {
            if (ids[k] >= used.size()) fail("Cell vertex index out of range.");
            used[ids[k]] = true;
        }
        if (d == 2) ids[3] = mesh.vertices.size();
        std::sort(ids.begin(),ids.end());
        if (std::adjacent_find(ids.begin(),ids.end()) != ids.end()) fail("Repeated cell vertex.");
        const int sign = orientation(mesh,ids);
        for (int omit=0; omit<=d; ++omit) {
            Face face{};
            int j = 0;
            for (int k=0; k<=d; ++k) if (k != omit) face[j++] = ids[k];
            const int side = omit % 2 ? -sign : sign;
            auto [it,added] = sides.emplace(face,side);
            if (!added) {
                if (it->second != -side) fail("Overlapping, duplicate or nonmanifold mesh cells.");
                it->second = 0;
            }
        }
    }
    if (std::find(used.begin(),used.end(),false) != used.end()) fail("Unused mesh vertex.");
    const auto validate = [&](const auto& facets, bool interior) {
        for (Id i=0; i<facets.size(); ++i) {
            poll(check,i);
            if (facets[i].tag <= 0) fail("Facet tags must be positive.");
            Face key = facets[i].nodes;
            if (d == 2) {
                if (key[1] < key[0]) std::swap(key[0],key[1]);
                key[2] = 0;
            } else std::sort(key.begin(),key.end());
            const auto it = sides.find(key);
            if (it == sides.end()) fail("Detached or repeated mesh facet.");
            if ((it->second == 0) != interior)
                fail("Incorrect boundary or interface facet incidence.");
            sides.erase(it);
        }
    };
    validate(mesh.boundary,false);
    validate(mesh.interfaces,true);
}

struct Selections {
    const Mesh& mesh;
    const Check& check;
    std::set<Edge> edges;

    Rows resolve(const Selection& s) {
        std::set<int> tags;
        for (int tag : s.tags)
            if (tag <= 0 || !tags.insert(tag).second) fail("Invalid or duplicate tag in '" + s.name + "'.");
        if (s.box) for (Id k=0; k<3; ++k) {
            const auto& b = *s.box;
            if (!std::isfinite(b[k]) || !std::isfinite(b[k+3]) || b[k] > b[k+3])
                fail("Invalid selection box in '" + s.name + "'.");
        }
        if (!s.inherited.empty()) {
            const auto n=s.entity==Entity::Region ? mesh.cells.size() :
                         s.entity==Entity::Boundary ? mesh.boundary.size() :
                         s.entity==Entity::Interface ? mesh.interfaces.size() : 0;
            if (!s.box || s.inherited.back()>=n ||
                std::adjacent_find(s.inherited.begin(),s.inherited.end(),std::greater_equal<Id>{})!=s.inherited.end())
                fail("Invalid inherited selection rows.");
            return s.inherited;
        }
        Rows result;
        auto unmatched = tags;
        const auto visit = [&](Id row, Id tag, std::span<const Id> nodes) {
            poll(check,row);
            if (!tags.empty() && (!std::in_range<int>(tag) || !tags.contains(static_cast<int>(tag)))) return;
            if (s.box) for (Id node : nodes) for (Id k=0; k<3; ++k) {
                const double x = mesh.vertices[node][k];
                if (x < (*s.box)[k] || x > (*s.box)[k+3]) return;
            }
            if (!tags.empty()) unmatched.erase(static_cast<int>(tag));
            result.push_back(row);
        };
        const auto tagged = [&](const auto& items, Id count) {
            for (Id i=0; i<items.size(); ++i)
                visit(i,items[i].tag,{items[i].nodes.data(),count});
        };
        switch (s.entity) {
        case Entity::Region: tagged(mesh.cells,mesh.dimension+1); break;
        case Entity::Boundary: tagged(mesh.boundary,mesh.dimension); break;
        case Entity::Interface: tagged(mesh.interfaces,mesh.dimension); break;
        case Entity::Vertex:
            for (Id i=0; i<mesh.vertices.size(); ++i) visit(i,i+1,{&i,1});
            break;
        case Entity::Edge: {
            if (edges.empty()) for (Id i=0; i<mesh.cells.size(); ++i) {
                poll(check,i);
                const auto& v = mesh.cells[i].nodes;
                for (int a=0; a<mesh.dimension; ++a) for (int b=a+1; b<=mesh.dimension; ++b)
                    edges.insert({std::min(v[a],v[b]),std::max(v[a],v[b])});
            }
            Id i = 0;
            for (const auto& edge : edges) {
                visit(i,i+1,edge);
                ++i;
            }
            break;
        }
        default: fail("Unknown selection entity.");
        }
        if (!unmatched.empty()) fail("Unmatched tag " + std::to_string(*unmatched.begin()) + " in '" + s.name + "'.");
        if (result.empty()) fail("Empty selection '" + s.name + "'.");
        return result;
    }
};

detail::Units physics(const Field& f) {
    if (f.physics=="equation") {
        if (f.unit.empty() || f.sourceUnit.empty() || parseUnit(f.sourceUnit).scale!=1 ||
            parseUnit(f.unit).scale!=1)
            fail("A general equation needs a field unit and source_unit in coherent SI.");
        const auto flux="("+f.sourceUnit+")*m";
        return {f.unit,flux+"*m/("+f.unit+")",f.sourceUnit,flux,flux+"/("+f.unit+")"};
    }
    if (!f.sourceUnit.empty()) fail("Only custom equations accept source_unit.");
    if (f.physics == "heat") return {"K","W/(m*K)","W/m^3","W/m^2","W/(m^2*K)"};
    if (f.physics == "electric") return {"V","S/m","A/m^3","A/m^2","S/m^2"};
    fail("Unsupported stationary physics '" + f.physics + "'.");
}

void validateField(const Field& f) {
    const Id w = f.width;
    if (w == 0 || w > 64) fail("Field width must be between 1 and 64.");
    switch (f.type) {
    case FieldType::Real: if (w != 1) fail("Real fields require width 1."); break;
    case FieldType::Complex: if (w != 2) fail("Complex fields require width 2."); break;
    case FieldType::Vector: break;
    case FieldType::Tensor: {
        const Id n = static_cast<Id>(std::sqrt(w));
        if (n*n != w) fail("Tensor fields require square width.");
        break;
    }
    case FieldType::Algebra: if (f.algebra.empty()) fail("Missing algebra identity."); break;
    default: fail("Unknown field type.");
    }
    if (f.type != FieldType::Algebra && !f.algebra.empty()) fail("Unexpected field algebra identity.");
    if (!f.initial.empty() && f.initial.size() != w && f.initial.size() != 1) fail("Invalid initial field width.");
    for (double x : f.initial) if (!std::isfinite(x)) fail("Nonfinite initial field.");
    if (scaleToSI(f.unit,physics(f).field) != 1) fail("Use coherent SI field units.");
}

double scaled(double x, double factor) {
    const double result = x*factor;
    if (!std::isfinite(result) || (x != 0 && result == 0)) fail("Nonfinite or unrepresentable SI quantity.");
    return result;
}

double value(const Quantity& q, std::string_view unit, Id width=1, Id coordinate=0) {
    if (q.values.size() != 1 && q.values.size() != width) fail("Invalid quantity width.");
    const double factor = scaleToSI(q.unit,unit);
    for (double x : q.values) scaled(x,factor);
    return scaled(q.values[q.values.size() == 1 ? 0 : coordinate],factor);
}

double conductance(const Quantity& q, std::string_view unit, Id width, Id coordinate, const char* kind) {
    const double h = value(q,unit,width,coordinate);
    if (std::any_of(q.values.begin(),q.values.end(),[](double x) { return x < 0; }))
        fail(std::string("Negative ") + kind + " conductance.");
    return h;
}

void absent(const Quantity& q) {
    if (!q.values.empty() || !q.unit.empty()) fail("Unexpected condition quantity.");
}

Tensor tensor(const Quantity& q, std::string_view unit, int d) {
    const auto n = q.values.size();
    if (n != 1 && n != static_cast<Id>(d*d) && n != 9) fail("Invalid conductivity shape.");
    const double factor = scaleToSI(q.unit,unit);
    const int stride = n == 9 ? 3 : d;
    Tensor result{}, lower{};
    for (int i=0; i<d; ++i) for (int j=0; j<d; ++j) {
        const double x = n == 1 ? (i == j ? q.values[0] : 0) : q.values[stride*i+j];
        result[3*i+j] = scaled(x,factor);
    }
    // Cholesky on the active block, retaining the original row-major coefficients.
    for (int i=0; i<d; ++i) for (int j=0; j<=i; ++j) {
        double a = result[3*i+j];
        if (a != result[3*j+i]) fail("Conductivity must be symmetric.");
        for (int k=0; k<j; ++k) a -= lower[3*i+k]*lower[3*j+k];
        if (!std::isfinite(a) || (i == j && a <= 0)) fail("Conductivity must be positive definite.");
        lower[3*i+j] = i == j ? std::sqrt(a) : a/lower[3*j+j];
    }
    return result;
}

struct Assignments {
    std::map<std::string,Rows> rows;
    std::map<std::string,const Selection*> names;

    const Rows& get(const std::string& name, Entity entity) const {
        if (findNamed(names,name,"selection")->entity != entity)
            fail("Wrong entity for selection '" + name + "'.");
        return rows.at(name);
    }
};

void materials(Problem& p, const Component& c, const Field& f, Id coordinate,
               const Assignments& a, const Check& check,std::vector<Id>* mapping) {
    const auto units = physics(f);
    named(c.materials,"material");
    if (mapping) mapping->resize(c.mesh.cells.size());
    else {
        p.conductivity.resize(c.mesh.cells.size());
        p.source.resize(c.mesh.cells.size());
    }
    std::vector<bool> covered(c.mesh.cells.size());
    for (const auto& material : c.materials) {
        const auto& cells = a.get(material.selection,Entity::Region);
        const auto properties = named(material.properties,"property");
        for (const auto& prop : material.properties) {
            if (!prop.expression.empty()) {
                if (!mapping) fail("Material expressions require compileSystem.");
                if (!prop.data.values.empty()) fail("Choose either values or an expression for a material property.");
                parseUnit(prop.data.unit);
                continue;
            }
            if (prop.data.values.empty()) fail("Empty material property '" + prop.name + "'.");
            const double factor = parseUnit(prop.data.unit).scale;
            for (double x : prop.data.values) scaled(x,factor);
        }
        if (mapping) {
            for (const auto cell:cells) {
                if (covered[cell]) fail("Overlapping material assignments at '" + material.name + "'.");
                covered[cell]=true;
                (*mapping)[cell]=static_cast<Id>(&material-c.materials.data());
            }
            continue;
        }
        // A material may be shared between electrical and thermal studies.
        const auto lookup = [&](const char* thermal, const char* electrical, const char* fallback) {
            auto it = properties.find(f.physics == "heat" ? thermal : electrical);
            if (it == properties.end()) it = properties.find(fallback);
            return it == properties.end() ? nullptr : &it->second->data;
        };
        const auto* k = lookup("thermal_conductivity","electrical_conductivity","conductivity");
        if (!k) fail("Missing " + f.physics + " conductivity in material '" + material.name + "'.");
        const Tensor K = tensor(*k,units.conductivity,c.mesh.dimension);
        const auto* source = lookup("heat_source","current_source","source");
        const double q = source ? value(*source,units.source,f.width,coordinate) : 0;
        for (Id i=0; i<cells.size(); ++i) {
            poll(check,i);
            const auto cell = cells[i];
            if (covered[cell]) fail("Overlapping material assignments at '" + material.name + "'.");
            covered[cell] = true;
            p.conductivity[cell] = K;
            p.source[cell] = q;
        }
    }
    if (std::find(covered.begin(),covered.end(),false) != covered.end())
        fail("Missing material coverage on one or more cells.");
}

void conditions(Problem& p, const Component& c, const Field& f, Id coordinate,
                const Assignments& a, const Check& check) {
    const auto units = physics(f);
    std::vector<bool> boundary(c.mesh.boundary.size()), interior(c.mesh.interfaces.size());
    const auto claim = [&](const std::string& name, Entity entity) -> const Rows& {
        const auto& ids = a.get(name,entity);
        auto& used = entity == Entity::Interface ? interior : boundary;
        for (Id i=0; i<ids.size(); ++i) {
            poll(check,i);
            if (used[ids[i]]) fail("Overlapping conditions at selection '" + name + "'.");
            used[ids[i]] = true;
        }
        return ids;
    };
    for (const auto& bc : c.conditions) {
        if (bc.field != f.name) continue;
        if (bc.type != "periodic" && !bc.paired.empty()) fail("Only periodic conditions use paired selections.");
        if (bc.type != "robin" && bc.type != "contact") absent(bc.coefficient);
        if (bc.type != "fixed" && bc.type != "flux" && bc.type != "robin") absent(bc.value);
        if (bc.type == "contact" || bc.type == "continuity") {
            const auto& facets = claim(bc.selection,Entity::Interface);
            if (bc.type == "contact") {
                const double h = conductance(bc.coefficient,units.transfer,f.width,coordinate,"contact");
                p.contacts.push_back({facets,h});
            }
            continue;
        }
        Boundary b;
        b.facets = claim(bc.selection,Entity::Boundary);
        if (bc.type == "fixed") {
            b.type = BoundaryType::Fixed;
            b.value = value(bc.value,units.field,f.width,coordinate);
        } else if (bc.type == "flux") {
            b.type = BoundaryType::Flux;
            b.value = value(bc.value,units.flux,f.width,coordinate);
        } else if (bc.type == "robin") {
            b.type = BoundaryType::Robin;
            b.value = value(bc.value,units.field,f.width,coordinate);
            b.coefficient = conductance(bc.coefficient,units.transfer,f.width,coordinate,"Robin");
        } else if (bc.type == "periodic") {
            b.type = BoundaryType::Periodic;
            b.paired = claim(bc.paired,Entity::Boundary);
            if (b.facets.size() != b.paired.size()) fail("Periodic selections must have equal size.");
        } else if (bc.type != "insulated") fail("Unknown condition type '" + bc.type + "'.");
        p.boundaries.push_back(std::move(b));
    }
}
} // namespace

Rows select(const Mesh& mesh, const Selection& selection, const Check& check) {
    validateMesh(mesh,check);
    return Selections{mesh,check,{}}.resolve(selection);
}

detail::Units detail::units(const Field& f) { return physics(f); }
Tensor detail::readTensor(const Quantity& q,std::string_view unit,int d) { return tensor(q,unit,d); }

Problem compile(const Model& model,const Study& study,Id coordinate,const Check& check) {
    return detail::compileBase(model,study,coordinate,check,nullptr);
}

Problem detail::compileBase(const Model& model,const Study& study,Id coordinate,
                            const Check& check,std::vector<Id>* mapping) {
    if (check) check();
    if (model.name.empty()) fail("Missing model name.");
    const auto components = named(model.components,"component");
    const auto& c = *findNamed(components,study.component,"component");
    const auto fields = named(c.fields,"field");
    const auto& f = *findNamed(fields,study.field,"field");
    // The shared-mesh compiler cannot account for independent field
    // supports or dynamic boundary data. Never silently omit their laws.
    for (const auto& tr : c.transfers)
        if (tr.from==f.name || tr.to==f.name) fail("Use solveDomains for transfers.");
    for (const auto& k : c.kinetics)
        if (k.field==f.name) fail("Use solveDomains for kinetics.");
    for (const auto& bc : c.conditions)
        if (bc.field==f.name && (!bc.valueLaw.empty() || !bc.coefficientLaw.empty()))
            fail("Use solveDomains for boundary expressions.");
    if (!c.parameters.empty()) fail("Use solveDomains for model parameters.");
    if (!f.interfaceKind.empty() || !c.reactions.empty()) fail("Use solveDomains for physics interfaces and reactions.");
    if (f.location != Entity::Region) fail("Stationary studies require region fields.");
    if (coordinate >= f.width) fail("Field coordinate out of range.");

    const auto& limits = study.limits;
    if (!(limits.tolerance > 0 && limits.tolerance < 1) || !limits.maxIterations ||
        !limits.maxCells || !limits.maxDofs || !limits.maxBytes)
        fail("Invalid study limits.");
    if (c.mesh.cells.size() > limits.maxCells || c.mesh.vertices.size() > limits.maxDofs)
        fail("Mesh exceeds study cell or degree of freedom limit.");
    Id remaining = limits.maxBytes;
    const auto reserve = [&](Id count, Id bytes) {
        if (count > remaining / bytes) fail("Model compilation exceeds study memory limit.");
        remaining -= count*bytes;
    };
    // Allow for ordered facet/edge maps, the SI mesh, properties and row indices.
    reserve(c.mesh.cells.size(),768);
    reserve(c.mesh.vertices.size(),128);
    reserve(c.mesh.boundary.size(),128);
    reserve(c.mesh.interfaces.size(),128);

    Problem problem;
    problem.limits = limits;
    problem.thickness = value(c.thickness,"m");
    if (problem.thickness <= 0 || (c.mesh.dimension == 3 && problem.thickness != 1))
        fail("Positive thickness applies only to planar meshes.");
    const double length = scaleToSI(c.lengthUnit,"m");
    problem.mesh = c.mesh;
    for (Id i=0; i<problem.mesh.vertices.size(); ++i) {
        poll(check,i);
        for (auto& x : problem.mesh.vertices[i]) x = scaled(x,length);
    }
    validateMesh(problem.mesh,check);

    // Resolve boxes on the input coordinates, preserving exact face locations.
    Assignments assignments{{},named(c.selections,"selection")};
    Selections selections{c.mesh,check,{}};
    for (const auto& s : c.selections) {
        auto rows = selections.resolve(s);
        reserve(rows.size(),sizeof(Id));
        assignments.rows.emplace(s.name,std::move(rows));
    }
    for (const auto& field : c.fields) {
        validateField(field);
        if (!field.selection.empty()) {
            const auto& support = assignments.get(field.selection,field.location);
            if (&field == &f && support.size() != c.mesh.cells.size())
                fail("Stationary studies require full region support.");
        }
    }
    for (const auto& bc : c.conditions) findNamed(fields,bc.field,"field");
    if (!f.initial.empty()) problem.initial=f.initial[f.initial.size()==1 ? 0 : coordinate];
    if (!mapping && (!f.initialExpression.empty() || !c.exchanges.empty()))
        fail("Spatial initial conditions and surface exchange require compileTransient.");
    if (!mapping && (f.physics=="equation" || !c.equations.empty() || !c.couplings.empty()))
        fail("Equation or coupling declarations require compileSystem.");
    materials(problem,c,f,coordinate,assignments,check,mapping);
    conditions(problem,c,f,coordinate,assignments,check);
    return problem;
}
} // namespace penta::mp
