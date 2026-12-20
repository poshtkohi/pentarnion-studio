#include "penta/domain.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id = std::size_t;
using Face = std::array<Id,3>;
using Vector = std::array<long double,3>;

void poll(const Check& check, Id i) {
    if (check && i%1024==0) check();
}

double finite(long double x) {
    const auto d = static_cast<double>(x);
    if (!std::isfinite(d)) throw std::invalid_argument("Unrepresentable domain geometry.");
    return d;
}

long double dot(const Vector& a,const Vector& b) {
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}

Vector cross(const Vector& a,const Vector& b) {
    return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
}

// Dual edges give P1 gradients in the affine hull of a segment, triangle
// or tetrahedron. Normalize before forming products on small SI meshes.
void geometry(const Domain& domain,DomainElement& element) {
    const auto& nodes = element.cell.nodes;
    const auto& origin = domain.points[nodes[0]];
    std::array<Vector,3> edges{};
    long double h = 0;
    for (int i=1; i<domain.corners; ++i) {
        const auto& point = domain.points[nodes[i]];
        for (int j=0; j<3; ++j) {
            const long double delta = static_cast<long double>(point[j])-origin[j];
            edges[i-1][j] = delta;
            h = std::max(h,std::abs(delta));
        }
    }
    if (!(h>0 && std::isfinite(h))) throw std::invalid_argument("Invalid domain element scale.");
    for (auto& edge : edges) for (auto& x : edge) x /= h;
    const auto& [a,b,c] = edges;
    std::array<Vector,4> g{};
    long double divisor,measure;
    if (domain.corners==2) {
        divisor = dot(a,a);
        measure = std::sqrt(divisor)*h*domain.thickness;
        g[1] = a;
    } else if (domain.corners==3) {
        const auto n = cross(a,b);
        divisor = dot(n,n);
        measure = std::sqrt(divisor)*h*h*domain.thickness/2;
        g[1] = cross(b,n);
        g[2] = cross(n,a);
    } else {
        g[1] = cross(b,c);
        g[2] = cross(c,a);
        g[3] = cross(a,b);
        divisor = dot(a,g[1]); // retain orientation even for inverted input order
        measure = std::abs(divisor)*h*h*h/6;
    }
    element.measure = finite(measure);
    if (element.measure<=0 || divisor==0)
        throw std::invalid_argument("Degenerate domain element or measure underflow.");
    for (int j=0; j<3; ++j) {
        for (int i=1; i<domain.corners; ++i) g[0][j] -= g[i][j];
        for (int i=0; i<domain.corners; ++i) element.gradients[i][j] = finite(g[i][j]/divisor/h);
    }
}

// Only the selected facets need owner lists. A sorted key makes input
// facet winding immaterial, including the unused slot in a planar edge.
Face key(Face f,int d) {
    if (d==2) f[2] = 0;
    std::sort(f.begin(),f.end());
    return f;
}

void attachOwners(const Mesh& mesh, Domain& domain, const Check& check) {
    const int d = mesh.dimension;
    const bool interior = domain.location==Entity::Interface;
    const auto& rows = interior ? mesh.interfaces : mesh.boundary;
    std::map<Face,Id> pending;
    for (Id i=0; i<domain.elements.size(); ++i) {
        poll(check,i);
        if (!pending.emplace(key(rows[domain.elements[i].parent].nodes,d),i).second)
            throw std::invalid_argument("Repeated domain facet.");
    }
    for (Id i=0; i<mesh.cells.size() && !pending.empty(); ++i) {
        poll(check,i);
        const auto& cell = mesh.cells[i];
        for (int omit=0; omit<=d; ++omit) {
            Face face{};
            int k=0;
            for (int j=0; j<=d; ++j) if (j!=omit) face[k++] = cell.nodes[j];
            const auto it = pending.find(key(face,d));
            if (it==pending.end()) continue;
            auto& ids = domain.elements[it->second].owners;
            if (ids[0]==noDomainIndex) ids[0]=i;
            else ids[1]=i;
            if (!interior || ids[1]!=noDomainIndex) pending.erase(it);
        }
    }
    if (!pending.empty()) throw std::invalid_argument("Facet is missing a domain owner.");
}
} // namespace

Domain buildDomain(const Mesh& mesh,Entity location,std::span<const Id> rows,
                   double thickness,const Check& check) {
    if (check) check();
    if (location!=Entity::Region && location!=Entity::Boundary && location!=Entity::Interface)
        throw std::invalid_argument("Domain support must be region, boundary or interface.");
    if (!std::isfinite(thickness) || thickness<=0 || (mesh.dimension==3 && thickness!=1))
        throw std::invalid_argument("Positive thickness applies only to planar domains.");

    // Reuse all model checks including non-manifold incidence, orientation,
    // duplicate facets and interior versus exterior classification.
    const auto all = select(mesh,{"domain",location,{},{}},check);
    if (rows.empty()) rows = all;
    if (rows.size()>all.size()) throw std::invalid_argument("Too many domain rows.");
    Domain domain;
    domain.location = location;
    domain.dimension = mesh.dimension;
    domain.corners = mesh.dimension+(location==Entity::Region ? 1 : 0);
    domain.thickness = thickness;
    domain.local.assign(mesh.vertices.size(),noDomainIndex);
    domain.elementOf.assign(all.size(),noDomainIndex);
    domain.elements.reserve(rows.size());
    long double total = 0;
    for (Id i=0; i<rows.size(); ++i) {
        poll(check,i);
        const Id row = rows[i];
        if (row>=all.size()) throw std::invalid_argument("Domain row is out of range.");
        if (domain.elementOf[row]!=noDomainIndex) throw std::invalid_argument("Repeated domain row.");
        domain.elementOf[row] = i;
        auto& e = domain.elements.emplace_back();
        e.parent = row;
        if (location==Entity::Region) {
            e.cell = mesh.cells[row];
            e.owners[0] = row;
        } else {
            const auto& f = (location==Entity::Boundary ? mesh.boundary : mesh.interfaces)[row];
            e.cell.tag = f.tag;
            std::copy_n(f.nodes.begin(),domain.corners,e.cell.nodes.begin());
        }
        for (int j=0; j<domain.corners; ++j) {
            const Id vertex = e.cell.nodes[j];
            auto& local = domain.local[vertex];
            if (local==noDomainIndex) {
                local = domain.points.size();
                domain.points.push_back(mesh.vertices[vertex]);
                domain.vertices.push_back(vertex);
                domain.weights.push_back(0);
            }
            e.cell.nodes[j] = local;
        }
        geometry(domain,e);
        const double w = e.measure/domain.corners;
        if (w<=0) throw std::invalid_argument("Domain nodal weight underflow.");
        for (int j=0; j<domain.corners; ++j) domain.weights[e.cell.nodes[j]] += w;
        total += e.measure;
    }
    domain.measure = finite(total);
    if (location!=Entity::Region) attachOwners(mesh,domain,check);
    if (check) check();
    return domain;
}

} // namespace penta::mp
