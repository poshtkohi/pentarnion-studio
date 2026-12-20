#include "penta/high_order.hpp"
#include "penta/spaces.hpp"
#include <memory>
#include "penta/kinetics.hpp"
#include "penta/assembly.hpp"
#include "coupled_core.hpp"
#include "model_detail.hpp"

#include <Eigen/LU>
#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <set>
#include <utility>

namespace penta::mp {
namespace {
using Id=std::size_t;
using coupled_detail::Sparse;
using coupled_detail::Vector;
using coupled_detail::Triplet;
using coupled_detail::poll;
using coupled_detail::finite;
constexpr auto none=noDomainIndex;

void need(bool valid,const std::string& message) {
    if (!valid) throw std::invalid_argument(message);
}
template<class T> const T& named(const std::vector<T>& items,const std::string& name) {
    const T* result=nullptr;
    for (const auto& item:items) if (item.name==name) {
        need(!result,"Duplicate name '"+name+"'.");
        result=&item;
    }
    need(result,"Unknown name '"+name+"'.");
    return *result;
}
template<class T> void distinct(const std::vector<T>& items) {
    std::set<std::string> names;
    for (const auto& item:items)
        need(!item.name.empty() && names.insert(item.name).second,"Empty or repeated name '"+item.name+"'.");
}
double scalar(const Quantity& q,const std::string& unit) {
    need(q.values.size()==1,"Supply one scalar in units compatible with "+unit+".");
    const double value=q.values.front()*scaleToSI(q.unit,unit);
    finite(value);
    return value;
}
double thickness(const Component& c) {
    const double h=scalar(c.thickness,"m");
    need(h>0 && (c.mesh.dimension==2 || h==1),"Use positive thickness in 2D only.");
    return h;
}
Mesh inMetres(const Component& c) {
    auto m=c.mesh;
    const double factor=scaleToSI(c.lengthUnit,"m");
    for (auto& p:m.vertices) for (double& x:p) { x*=factor; finite(x); }
    return m;
}
std::vector<Id> selected(const Component& c,Entity location,const std::string& selection,const Check& check) {
    if (selection.empty()) {
        need(location==Entity::Region,"Name the support of each surface field.");
        return {};
    }
    const auto& s=named(c.selections,selection);
    need(s.entity==location,"Selection '"+selection+"' has the wrong entity type.");
    auto rows=select(c.mesh,s,check);
    need(!rows.empty(),"Empty support '"+selection+"'.");
    return rows;
}
}
Domain domainSupport(const Component& c,Entity location,const std::string& selection,const Check& check) {
    const auto rows=selected(c,location,selection,check);
    return buildDomain(inMetres(c),location,rows,thickness(c),check);
}
bool needsDomains(const Component& c,const SystemStudy& study) {
    auto active=[&](const std::string& f){return std::find(study.fields.begin(),study.fields.end(),f)!=study.fields.end();};
    if (!c.parameters.empty() || !c.reactions.empty()) return true;
    for (const auto& bc:c.conditions) if (active(bc.field) && (!bc.valueLaw.empty() || !bc.coefficientLaw.empty())) return true;
    for (const auto& k:c.kinetics) if (active(k.field)) return true;
    for (const auto& tr:c.transfers) if (active(tr.from) || active(tr.to)) return true;
    // A named selection of the entire mesh is also legal for the
    // original vector, algebra, periodic and thermal-contact solvers.
    std::set<std::string> full;
    for (const auto& f:c.fields) if (active(f.name)) {
        if (!f.interfaceKind.empty() || f.location==Entity::Interface) return true;
        if (f.location==Entity::Region && !f.selection.empty() && full.insert(f.selection).second) {
            const auto& s=named(c.selections,f.selection);
            if (s.entity!=Entity::Region || ((!s.tags.empty() || s.box) &&
                select(c.mesh,s).size()!=c.mesh.cells.size())) return true;
        }
    }
    return false;
}

namespace {
// Only referenced states are gathered. At a shared geometric vertex a
// volume is available only when it owns the element or one adjacent cell.
struct Law {
    double constant=0,scale=1;
    std::optional<LocalLaw> formula;
    std::vector<Id> uses;
};
struct Terms {
    ConstitutiveLaw law;
    std::vector<Id> inputs;
    double capacity=0;
};
struct Block {
    const Field* field;
    const Domain* support;
    Id offset;
    std::vector<Terms> laws;
    std::vector<Id> lawByElement;
    std::vector<double> mass;
    const Space* space=nullptr;
    std::vector<double> storage, testWeight; // higher-order signed moments and positive diagonal
    bool algebraic=false;
    bool kinetics=false;
    explicit Block(const Field& f,const Domain& d,Id first)
        :field(&f),support(&d),offset(first),mass(d.points.size()) {}
};
struct ReactionRule {
    std::vector<Id> participants;
    std::vector<double> coefficients;
    Law rate;
};
struct FaceRule {
    const Domain* side;
    Id a,b; // b=none for exterior conditions
    std::string type;
    Law rate,coefficient;
    const Space* space=nullptr;
};
struct Value {
    double number=0;
    std::array<double,16> derivative{};
};
struct Engine {
    const Component& c;
    const SystemStudy& study;
    const NonlinearOptions& opt;
    std::optional<TimeOptions> time;
    const Check& check;
    Mesh mesh;
    double h=1,now=0,dt=0;
    Id count,step=0,size=0,bytes;
    std::map<std::pair<Entity,std::string>,Domain> domains;
    std::vector<Block> blocks;
    std::vector<Id> materials;
    std::vector<FaceRule> faces;
    std::vector<ReactionRule> reactions;
    std::vector<Id> heat; // receiver of power, indexed by electric block
    std::vector<bool> fixed;
    Vector x,prev,older,residual;
    std::vector<Triplet> entries;
    std::vector<double> exchange,scales;
    bool jacobian=false;
    const Discretization* higher=nullptr;
    std::map<std::pair<const Domain*,std::vector<int>>,Space> spaces;
    std::vector<double> boundaryRate;
    TransientSolution result;
    SystemSolution& out=result.final;

    Engine(const Component& component,const SystemStudy& request,std::optional<TimeOptions> schedule,const Check& cancel)
        :c(component),study(request),opt(study.options),time(schedule),check(cancel),count(study.fields.size()),bytes(study.limits.maxBytes) {}

    void budget(Id n,Id unit) {
        if (n>bytes/unit) throw std::length_error("Domain study memory budget exceeded.");
        bytes-=n*unit;
    }
    const Domain& support(Entity kind,const std::string& selection) {
        auto [it,inserted]=domains.try_emplace({kind,selection});
        if (inserted) {
            const auto rows=selected(c,kind,selection,check);
            budget(mesh.vertices.size()+mesh.cells.size()+mesh.interfaces.size()+mesh.boundary.size(),sizeof(Id));
            budget(rows.empty()?mesh.cells.size():rows.size(),sizeof(DomainElement)+256);
            it->second=buildDomain(mesh,kind,rows,h,check);
        }
        return it->second;
    }
    Id fieldId(const std::string& name) const {
        const auto it=std::find(study.fields.begin(),study.fields.end(),name);
        need(it!=study.fields.end(),"Missing study field '"+name+"'.");
        return Id(it-study.fields.begin());
    }
    Law formula(const std::string& text,double factor=1) const {
        Law law;
        law.scale=factor;
        law.formula.emplace(text,mesh.dimension,study.fields,c.parameters);
        for (Id j=0;j<count;++j) if (law.formula->uses(j)) law.uses.push_back(j);
        return law;
    }
    Law quantity(const Quantity& q,const std::string& text,const std::string& unit) const {
        if (text.empty()) { Law l; l.constant=scalar(q,unit); return l; }
        need(q.values.empty(),"Choose numeric data or a formula.");
        return formula(text,scaleToSI(q.unit,unit));
    }
    static bool covers(const Domain& field,const Domain& site,const DomainElement& e) {
        if (field.location==site.location) return field.elementOf.at(e.parent)!=none;
        if (field.location!=Entity::Region) return false;
        for (Id owner:e.owners) if (owner!=none && field.elementOf.at(owner)!=none) return true;
        return false;
    }
    void accessible(const Law& law,const Domain& d,const DomainElement& e) const {
        for (auto j:law.uses)
            if (!covers(*blocks[j].support,d,e))
                throw std::invalid_argument("Field '"+study.fields[j]+"' has no trace on the requested support.");
    }
    Id index(Id f,Id vertex) const {
        const auto& b=blocks[f];
        const Id i=b.support->local.at(vertex);
        if (i==none) throw std::invalid_argument("Missing field at selected vertex.");
        return b.offset+i;
    }
    Value eval(const Law& law,Id vertex) const {
        Value v;
        if (!law.formula) { v.number=law.constant; return v; }
        std::array<double,16> states{};
        for (auto j:law.uses) states[j]=x[index(j,vertex)];
        const auto n=jacobian && !law.uses.empty()?count:0;
        try {
            v.number=law.scale*law.formula->evaluate(mesh.vertices[vertex],now,{states.data(),count},{v.derivative.data(),n});
        } catch (const std::domain_error& e) {
            throw coupled_detail::InvalidTrial(e.what());
        }
        finite(v.number);
        if (n) for (auto j:law.uses) v.derivative[j]*=law.scale;
        return v;
    }

    void timeline() {
        if (!time) return;
        const auto& t=*time;
        const double duration=t.end-t.start;
        need(duration>0 && std::isfinite(duration) && t.step>0 && std::isfinite(t.step) &&
             t.saveEvery && t.maxSteps && t.maxSteps<=100000 &&
             (t.method==TimeMethod::BDF2 || t.method==TimeMethod::BackwardEuler),"Invalid time settings.");
        double n=duration/t.step;
        const auto rounded=std::round(n);
        if (rounded>=1 && std::abs(n-rounded)<=32*std::numeric_limits<double>::epsilon()*rounded) n=rounded;
        need(n<=double(t.maxSteps),"Domain study step limit exceeded.");
        result.steps=std::max<Id>(1,Id(std::ceil(n)));
        dt=duration/double(result.steps);
        now=t.start;
        timeWeights(dt,false);
        const Id frames=2+(result.steps-1)/t.saveEvery;
        need(frames<=10000,"Saved frame limit exceeded.");
        budget(frames,256+96*count+sizeof(double)*size);
        result.frames.reserve(frames);
    }

    Terms terms(const Field& f,const Material* m,const KineticLaw* k) {
        Terms t;
        auto spatial=[&](const std::string& text,double factor=1.) {
            return SpatialLaw(text,mesh.dimension,study.fields,c.parameters,factor,f.location==Entity::Region && !k);
        };
        auto propertyLaw=[&](const Property& p,const std::string& unit) {
            if (p.expression.empty()) return SpatialLaw(scalar(p.data,unit));
            need(p.data.values.empty(),"Choose numeric data or a formula.");
            return spatial(p.expression,scaleToSI(p.data.unit,unit));
        };
        auto& law=t.law;
        law.positiveDiffusion=f.physics!="equation" || f.interfaceKind=="electrostatics";
        const auto units=detail::units(f);
        need(f.unit==units.field,"Use coherent SI field units.");
        const auto property=[&](const std::string& name)->const Property* {
            if (m) for (const auto& p:m->properties) if (p.name==name) return &p;
            return nullptr;
        };
        const auto* cap=property(f.name+"_capacity");
        if (cap) need(cap->expression.empty(),"Capacity must be constant within each material.");
        const auto& q=cap?cap->data:f.capacity;
        if (!q.values.empty() || !q.unit.empty())
            t.capacity=scalar(q,"("+units.source+")*s/("+units.field+")");
        else if (time && !(k && k->algebraic) && f.physics!="electric")
            throw std::invalid_argument("Specify capacity and capacity_unit for '"+f.name+"'.");
        if (cap && f.interfaceKind=="heat_transfer" && !f.capacity.values.empty())
            need(t.capacity==scalar(f.capacity,"J/(m^3*K)"),"Heat interface capacity conflicts with material capacity.");
        if (f.interfaceKind=="electrostatics") need(t.capacity==0,"Electrostatics requires zero capacity.");
        need(t.capacity>=0 && (!(k && k->algebraic) || !t.capacity),"Invalid capacity for kinetic state.");
        if (k) {
            need(f.physics=="equation" && (k->algebraic || !time || t.capacity>0),
                 "Local differential states require an equation and positive transient capacity.");
            law.source=spatial(k->formula);
            return t;
        }
        const auto* d=property(f.physics=="heat"?"thermal_conductivity":
                              f.physics=="electric"?"electrical_conductivity":f.name+"_diffusion");
        if (!d && (f.interfaceKind.empty() || f.physics!="equation")) d=property("conductivity");
        const auto* s=property(f.physics=="heat"?"heat_source":
                              f.physics=="electric"?"current_source":f.name+"_source");
        if (!s && (f.interfaceKind.empty() || f.physics!="equation")) s=property("source");
        bool hasD=false,hasS=false;
        std::array<bool,3> hasFlux{};
        for (const auto& eq:c.equations) if (eq.field==f.name &&
                (eq.material.empty() || (m && eq.material==m->name))) {
            need(eq.coordinate<=1,"Invalid coordinate for a scalar equation.");
            for (int a=0;a<3;++a) if (!eq.flux[a].empty()) {
                need(!hasFlux[a] && a<mesh.dimension && f.location==Entity::Region,
                     "Specify each volume flux component once and use the mesh dimension.");
                hasFlux[a]=true;
                law.flux[a]=spatial(eq.flux[a]);
            }
            if (!eq.diffusion.empty()) {
                need(!hasD,"Repeated domain diffusion.");
                hasD=true; law.diffusion=spatial(eq.diffusion);
            }
            if (!eq.source.empty()) {
                need(!hasS,"Repeated domain source.");
                hasS=true; law.source=spatial(eq.source);
            }
        }
        if (!hasD && d) law.diffusion=propertyLaw(*d,units.conductivity);
        if (!hasS && s) law.source=propertyLaw(*s,units.source);
        need(hasD || d || f.physics=="equation","Missing domain conductivity for '"+f.name+"'.");
        return t;
    }

    void prepareBlock(Block& b) {
        const auto& f=*b.field;
        const auto& d=*b.support;
        const KineticLaw* k=nullptr;
        for (const auto& law:c.kinetics) if (law.field==f.name) {
            need(!k,"Repeated kinetic law.");
            k=&law;
            b.algebraic=k->algebraic;
            b.kinetics=true;
        }
        for (const auto& eq:c.equations) if (eq.field==f.name) {
            need(!k,"Do not assign both kinetics and a transport equation to the same field.");
            if (!eq.material.empty()) {
                need(f.location==Entity::Region,"Surface materials are not defined in domain studies.");
                const auto id=Id(&named(c.materials,eq.material)-c.materials.data());
                need(std::any_of(d.elements.begin(),d.elements.end(),[&](const auto& e){return materials[e.parent]==id;}),
                     "Equation material is outside its field.");
            }
        }
        std::map<Id,Id> byMaterial;
        for (const auto& e:d.elements) {
            poll(check,b.lawByElement.size());
            const auto m=f.location==Entity::Region?materials[e.parent]:none;
            const auto [it,fresh]=byMaterial.emplace(m,b.laws.size());
            if (fresh) {
                auto law=terms(f,m==none?nullptr:&c.materials[m],k);
                std::set<Id> indices{fieldId(f.name)};
                for (auto* scalarLaw:{&law.law.diffusion,&law.law.source,&law.law.flux[0],
                                     &law.law.flux[1],&law.law.flux[2]})
                    for (auto j:scalarLaw->inputs()) indices.insert(j);
                law.inputs.assign(indices.begin(),indices.end());
                b.laws.push_back(std::move(law));
            }
            b.lawByElement.push_back(it->second);
            const auto& t=b.laws[it->second];
            for (auto j:t.inputs) if (!covers(*blocks[j].support,d,e))
                throw std::invalid_argument("Field '"+study.fields[j]+"' has no trace on the requested support.");
            if (higher) continue;
            const auto w=t.capacity*e.measure/d.corners;
            need(w>0 || t.capacity==0,"Capacity is below the representable range.");
            for (int a=0;a<d.corners;++a) b.mass[e.cell.nodes[a]]+=w;
        }
        if (higher) {
            initialiseHigher(b);
            return;
        }
        need(f.initial.size()<=1 || f.initial.size()==d.points.size(),"Initial data length differs from field support.");
        std::optional<Law> init;
        if (!f.initialExpression.empty()) {
            init=formula(f.initialExpression);
            need(init->uses.empty() && f.initial.empty(),"Initial data require a position/time formula or numeric values.");
        }
        for (Id i=0;i<d.points.size();++i) {
            const double v=init?eval(*init,d.vertices[i]).number:f.initial.empty()?0:f.initial[f.initial.size()==1?0:i];
            finite(v); finite(b.mass[i]);
            x[b.offset+i]=v;
        }
    }

    void transfer(const Transfer& tr) {
        need(tr.coordinate<=1,"Invalid scalar transfer coordinate.");
        const auto a=fieldId(tr.from),b=fieldId(tr.to);
        need((heat[a]==none)==(heat[b]==none),"Couple both electrical sides of a resistive contact to heat.");
        need(a!=b && !blocks[a].algebraic && !blocks[b].algebraic,"Invalid transfer endpoints.");
        const auto kind=named(c.selections,tr.selection).entity;
        need(kind==Entity::Boundary || kind==Entity::Interface,"Transfer needs an exterior or internal face selection.");
        const auto& side=support(kind,tr.selection);
        const auto& left=*blocks[a].support;
        const auto& right=*blocks[b].support;
        auto rateUnit=[](const Field& f){return f.location==Entity::Region?fluxUnit(f):sourceUnit(f);};
        const double scale=scaleToSI(tr.unit,rateUnit(*blocks[a].field));
        scaleToSI(tr.unit,rateUnit(*blocks[b].field));
        FaceRule rule{&side,a,b,"transfer",formula(tr.rate,scale),{}};
        for (const auto& e:side.elements) {
            need(covers(left,side,e) && covers(right,side,e),"Transfer endpoint missing from a selected face.");
            if (left.location==Entity::Region && right.location==Entity::Region) {
                need(kind==Entity::Interface,"Two volumes require an internal interface.");
                const bool l0=left.elementOf[e.owners[0]]!=none,l1=left.elementOf[e.owners[1]]!=none;
                const bool r0=right.elementOf[e.owners[0]]!=none,r1=right.elementOf[e.owners[1]]!=none;
                need(l0!=l1 && r0!=r1 && l0!=r0,"Transfer needs distinct volumes on opposite sides.");
            }
            accessible(rule.rate,side,e);
        }
        faces.push_back(std::move(rule));
    }

    void coupledPhysics() {
        heat.assign(count,none);
        std::set<std::pair<Id,Id>> seen;
        auto selectedField=[&](const std::string& name) {
            return std::find(study.fields.begin(),study.fields.end(),name)!=study.fields.end();
        };
        for (const auto& link:c.couplings) {
            const bool heating=link.kind=="joule_heating";
            need(heating || link.kind=="temperature_feedback","Unknown coupling '"+link.kind+"'.");
            const auto& electric=named(c.fields,heating?link.from:link.to);
            const auto& thermal=named(c.fields,heating?link.to:link.from);
            need(electric.physics=="electric" && thermal.physics=="heat",
                 "Joule heating requires electric to heat fields. Feedback uses heat to electric.");
            if (!selectedField(link.to)) continue;
            const Id from=fieldId(link.from),to=fieldId(link.to);
            need(seen.emplace(from,to).second,"Repeated field coupling.");
            if (heating) {
                need(heat[from]==none,"A current field can deposit power in only one temperature field.");
                heat[from]=to;
                for (const auto& cell:blocks[from].support->elements)
                    need(blocks[to].support->elementOf.at(cell.parent)!=none,
                         "The temperature field must cover all cells of '"+link.from+"'.");
            } else {
                bool usesTemperature=false;
                for (const auto& t:blocks[to].laws)
                    for (auto j:t.law.diffusion.inputs()) if (j==from) usesTemperature=true;
                need(usesTemperature,"temperature_feedback requires conductivity to depend on temperature.");
            }
        }
        for (const auto& r:c.reactions) {
            need(r.fields.size()>=2 && r.fields.size()<=16 && r.fields.size()==r.stoichiometry.size(),
                 "A reaction requires one coefficient per participating species.");
            for (const auto& key:r.fields) named(c.fields,key);
            if (std::none_of(r.fields.begin(),r.fields.end(),selectedField)) continue;
            ReactionRule reaction;
            std::set<Id> used;
            for (Id i=0;i<r.fields.size();++i) {
                const auto id=fieldId(r.fields[i]);
                const auto& b=blocks[id];
                need(used.insert(id).second && !b.algebraic && b.field->physics=="equation",
                     "Use distinct nonalgebraic species in a reaction.");
                const auto coefficient=r.stoichiometry[i];
                need(std::isfinite(coefficient) && coefficient!=0,"Use nonzero finite stoichiometry.");
                scaleToSI(r.unit,sourceUnit(*b.field));
                if (i) {
                    const auto& first=*blocks[reaction.participants.front()].support;
                    need(first.location==b.support->location && first.elementOf==b.support->elementOf,
                         "Reaction species must share a support. Use mptransfer between domains.");
                }
                reaction.participants.push_back(id);
                reaction.coefficients.push_back(coefficient);
            }
            const auto& first=blocks[reaction.participants.front()];
            reaction.rate=formula(r.rate,scaleToSI(r.unit,sourceUnit(*first.field)));
            for (const auto& e:first.support->elements) accessible(reaction.rate,*first.support,e);
            reactions.push_back(std::move(reaction));
        }
    }

    // Evaluate one rate for all participants. The source density in each
    // field and the assembled residual use the same lumped element weights.
    void reactionSources(bool recover) {
        for (const auto& r:reactions) {
            const auto& d=*blocks[r.participants.front()].support;
            for (Id e=0;e<d.elements.size();++e) {
                poll(check,e);
                const auto& cell=d.elements[e];
                const double weight=cell.measure/d.corners;
                for (int a=0;a<d.corners;++a) {
                    const auto vertex=d.vertices[cell.cell.nodes[a]];
                    const auto rate=eval(r.rate,vertex);
                    for (Id i=0;i<r.participants.size();++i) {
                        const auto id=r.participants[i],row=index(id,vertex);
                        const double factor=r.coefficients[i];
                        residual[row]-=weight*factor*rate.number;
                        derivatives(row,vertex,rate,-weight*factor);
                        if (recover) out.sources[id][e]+=factor*rate.number/d.corners;
                    }
                }
            }
        }
    }

    void conditions() {
        std::set<std::pair<Id,Id>> assigned;
        for (const auto& bc:c.conditions) {
            const auto& f=named(c.fields,bc.field);
            if (std::find(study.fields.begin(),study.fields.end(),bc.field)==study.fields.end()) continue;
            const Id a=fieldId(bc.field);
            need(f.location==Entity::Region && !blocks[a].kinetics,"Attach boundary conditions to a volume transport field.");
            need(bc.type=="fixed" || bc.type=="flux" || bc.type=="robin" || bc.type=="insulated",
                 "Domain studies use fixed, flux, insulated or Robin exterior conditions. Use mptransfer for interfaces.");
            const auto& side=support(Entity::Boundary,bc.selection);
            FaceRule rule{&side,a,none,bc.type,{},{}};
            const auto units=detail::units(f);
            if (bc.type!="insulated")
                rule.rate=quantity(bc.value,bc.valueLaw,bc.type=="flux"?units.flux:units.field);
            if (bc.type=="robin") rule.coefficient=quantity(bc.coefficient,bc.coefficientLaw,units.transfer);
            if (bc.type=="fixed") need(rule.rate.uses.empty(),"Fixed values can depend on position, time and parameters only.");
            for (const auto& e:side.elements) {
                need(assigned.emplace(a,e.parent).second,"Duplicate exterior condition.");
                need(covers(*blocks[a].support,side,e),"Boundary outside the selected region.");
                accessible(rule.rate,side,e);
                accessible(rule.coefficient,side,e);
            }
            if (bc.type!="insulated") faces.push_back(std::move(rule));
        }
        auto included=[&](const std::string& name){
            named(c.fields,name);
            return std::find(study.fields.begin(),study.fields.end(),name)!=study.fields.end();
        };
        for (const auto& tr:c.transfers) {
            const bool active=included(tr.from);
            need(active==included(tr.to),"Include both transfer endpoints in a study.");
            if (active) transfer(tr);
        }
        for (const auto& link:c.exchanges) {
            const bool active=included(link.volume);
            need(active==included(link.surface),"Include both exchange endpoints in a study.");
            if (active) {
                const auto& s=named(c.fields,link.surface);
                need(s.location!=Entity::Region && named(c.fields,link.volume).location==Entity::Region,
                     "Exchange requires a region and a surface.");
                transfer({s.selection,link.volume,link.surface,link.rate,link.unit});
            }
        }
    }
    void prescribe() {
        if (higher) {
            prescribeHigher();
            return;
        }
        std::fill(fixed.begin(),fixed.end(),false);
        for (const auto& face:faces) if (face.type=="fixed") {
            for (auto v:face.side->vertices) {
                const auto id=index(face.a,v);
                const auto value=eval(face.rate,v).number;
                if (fixed[id]) need(std::abs(x[id]-value)<=1e-12*(1+std::abs(value)),"Conflicting fixed data at shared point.");
                fixed[id]=true;
                x[id]=value;
            }
        }
    }

    void prepare() {
        poll(check);
        need(count>0 && count<=16,"Select 1 to 16 scalar fields.");
        need(opt.coupling==Coupling::FullyCoupled,"Domain studies use fully coupled Newton.");
        need(opt.tolerance>0 && opt.tolerance<1 && opt.absoluteTolerance>=0 && std::isfinite(opt.absoluteTolerance)
             && opt.relaxation>0 && opt.relaxation<=1 && opt.maxIterations>0 && opt.maxIterations<=1000 &&
             opt.maxBacktracks<=64 && (opt.scales.empty() || opt.scales.size()==count),"Invalid domain solver settings.");
        for (double s:opt.scales) need(s>0 && std::isfinite(s),"Invalid residual scale.");
        need(study.limits.maxIterations && c.mesh.cells.size()<=study.limits.maxCells,"Domain cell or iteration limit.");

        distinct(c.fields); distinct(c.selections); distinct(c.materials);
        budget(c.mesh.vertices.size()+c.mesh.cells.size()+c.mesh.interfaces.size()+c.mesh.boundary.size(),160);
        mesh=inMetres(c);
        h=thickness(c);
        LocalLaw("0",mesh.dimension,study.fields,c.parameters);
        for (const auto& eq:c.equations) named(c.fields,eq.field);
        for (const auto& k:c.kinetics) named(c.fields,k.field);
        materials.assign(mesh.cells.size(),none);
        for (Id i=0;i<c.materials.size();++i) {
            const auto& mat=c.materials[i];
            distinct(mat.properties);
            need(!mat.selection.empty(),"A material needs a named region.");
            for (auto row:selected(c,Entity::Region,mat.selection,check)) {
                need(materials.at(row)==none,"Overlapping materials.");
                materials[row]=i;
            }
        }
        need(std::find(materials.begin(),materials.end(),none)==materials.end(),"Material coverage is incomplete.");
        for (const auto& name:study.fields) {
            const auto& f=named(c.fields,name);
            need(f.type==FieldType::Real && f.width==1 && f.algebra.empty(),"Use real scalar fields in a domain study.");
            const auto& d=support(f.location,f.selection);
            need(f.location==Entity::Region || f.physics=="equation","Surface fields require general equations.");
            const auto* space=higher?&getSpace(d,higher->localOrders.at(blocks.size())):nullptr;
            const Id dofs=space?space->points.size():d.points.size();
            if (dofs>study.limits.maxDofs-size || dofs>1000000-size)
                throw std::length_error("Combined domain DOF limit.");
            blocks.emplace_back(f,d,size);
            if (space) {
                auto& b=blocks.back();
                b.space=space;
                b.mass.resize(dofs);
                b.storage.resize(dofs);
                b.testWeight.resize(dofs);
            }
            size+=dofs;
            budget(d.elements.size(),128);
        }
        need(size>0,"Empty domain system.");
        budget(size,256);
        timeline();
        x=Vector::Zero(size); fixed.resize(size);
        for (auto& b:blocks) prepareBlock(b);
        if (time) need(std::any_of(blocks.begin(),blocks.end(),[](const auto& b){
            return std::any_of(b.mass.begin(),b.mass.end(),[](double v){return v>0;});
        }),"Transient study requires a positive capacity.");
        coupledPhysics();
        conditions();
        if (higher) {
            boundaryRate.resize(size);
            for (auto& face:faces) face.space=&getSpace(*face.side,{1});
        }
        prescribe();
        prev=older=x;
        exchange.assign(count,0);
        out.fields.resize(count);
        out.sources.resize(count);
        out.integrals.resize(count);
        for (Id j=0;j<count;++j) {
            const auto& d=*blocks[j].support;
            auto& r=out.fields[j];
            r.points=higher?blocks[j].space->points:d.points;
            r.measure=higher?blocks[j].space->measure:d.measure;
            for (const auto& e:d.elements) r.cells.push_back(e.cell);
            r.flux.resize(d.elements.size());
            if (higher && d.location==Entity::Region) {
                budget(d.elements.size(),sizeof(std::array<double,4>));
                r.faceFlux.resize(d.elements.size());
            }
            out.sources[j].resize(d.elements.size());
        }
    }

    void entry(Id i,Id j,double v) {
        if (!jacobian || !v || fixed[i] || fixed[j]) return;
        finite(v);
        if (entries.size()>=bytes/96) throw std::length_error("Domain Jacobian exceeds the memory budget.");
        entries.emplace_back(int(i),int(j),v);
    }
    void derivatives(Id row,Id vertex,const Value& v,double w) {
        if (jacobian) for (Id j=0;j<count;++j)
            if (v.derivative[j]!=0) entry(row,index(j,vertex),w*v.derivative[j]);
    }

    // P1 fluxes use the element mean of nodal laws and a constant gradient.
    // Source, reaction and surface terms use lumped nodal quadrature. Each
    // term differentiates through the values and every active gradient.
    void elements(Id id,bool recover) {
        const auto& b=blocks[id];
        const auto& d=*b.support;
        const int n=d.corners,dim=d.dimension;
        const Id receiver=heat[id];
        for (Id l=0;l<d.elements.size();++l) {
            poll(check,l);
            const auto& e=d.elements[l];
            const auto& terms=b.laws[b.lawByElement[l]];
            const double w=e.measure/n;
            std::array<Id,4> vertices{},rows{};
            std::array<Sample,16> state{};
            for (int a=0;a<n;++a) {
                const auto local=e.cell.nodes[a];
                vertices[a]=d.vertices[local];
                rows[a]=b.offset+local;
            }
            for (auto j:terms.inputs) {
                const double reference=x[index(j,vertices[0])];
                for (int a=1;a<n;++a) {
                    const double delta=x[index(j,vertices[a])]-reference;
                    for (int k=0;k<dim;++k) state[j].gradient[k]+=e.gradients[a][k]*delta;
                }
            }
            const Id target=receiver==none?none:blocks[receiver].support->elementOf[e.parent];
            Point flux{};
            // The derivative of a scalar density contributes at the sample
            // vertex itself and via the shape gradients at all corners.
            auto scalarJac=[&](Id row,Id j,int a,double value,const Point& gradient) {
                if (value!=0) entry(row,index(j,vertices[a]),-w*value);
                if (gradient==Point{}) return;
                for (int k=0;k<n;++k) {
                    double v=0;
                    for (int p=0;p<dim;++p) v+=gradient[p]*e.gradients[k][p];
                    entry(row,index(j,vertices[k]),-w*v);
                }
            };
            for (int a=0;a<n;++a) {
                const auto v=vertices[a];
                for (auto j:terms.inputs) state[j].value=x[index(j,v)];
                ElementResponse value;
                try {
                    evaluateLaw(terms.law,dim,id,mesh.vertices[v],now,{state.data(),count},
                                jacobian,receiver!=none,value);
                } catch (const std::domain_error& error) {
                    throw coupled_detail::InvalidTrial(b.field->name+": "+error.what());
                }
                residual[rows[a]]-=w*value.source;
                for (int p=0;p<dim;++p) flux[p]+=value.flux[p]/n;
                if (recover) out.sources[id][l]+=value.source/n;
                if (receiver!=none) {
                    residual[index(receiver,v)]-=w*value.power;
                    if (recover) {
                        out.sources[receiver][target]+=value.power/n;
                        out.fields[receiver].jouleBulk+=w*value.power;
                    }
                }
                if (!jacobian) continue;
                for (auto j:terms.inputs) {
                    const auto& partial=value.jac[j];
                    scalarJac(rows[a],j,a,partial.sourceValue,partial.sourceGradient);
                    if (receiver!=none) {
                        const auto& q=value.powerJac[j];
                        scalarJac(index(receiver,v),j,a,q.value,q.gradient);
                    }
                    for (int i=0;i<n;++i) {
                        // Weak form uses -grad(test) dot physical flux.
                        double factor=0;
                        Point derivative{};
                        for (int p=0;p<dim;++p) {
                            factor+=partial.fluxValue[p]*e.gradients[i][p];
                            for (int k=0;k<dim;++k)
                                derivative[k]+=partial.fluxGradient[3*p+k]*e.gradients[i][p];
                        }
                        scalarJac(rows[i],j,a,factor,derivative);
                    }
                }
            }
            if (recover) out.fields[id].flux[l]=flux;
            for (int i=0;i<n;++i) {
                double load=0;
                for (int k=0;k<dim;++k) load+=flux[k]*e.gradients[i][k];
                residual[rows[i]]-=e.measure*load;
            }
        }
    }

    // A zero-thickness electrical contact dissipates j_n * (V_left-V_right).
    // The two terms see the identical signed current and voltage jump.
    // A continuous heat field gets the full load. Distinct sides split it.
    void contactPower(const FaceRule& f,Id v,double weight,const Value& q,bool recover) {
        const auto ta=heat[f.a],tb=heat[f.b];
        if (ta==none && tb==none) return;
        const Id a=index(f.a,v),b=index(f.b,v);
        const double drop=x[a]-x[b];
        auto add=[&](Id field,double w) {
            const auto row=index(field,v);
            const double power=w*drop*q.number;
            residual[row]-=power;
            if (recover) out.fields[field].jouleContact+=power;
            derivatives(row,v,q,-w*drop);
            entry(row,a,-w*q.number);
            entry(row,b,w*q.number);
        };
        if (ta==tb) add(ta,weight);
        else { add(ta,weight/2); add(tb,weight/2); }
    }

    void surface(const FaceRule& f,bool recover) {
        if (f.type=="fixed") return;
        // The exact same signed amount enters the two residuals, once
        // per face vertex, independent of the orientation of the face.
        Id i=0;
        for (Id v:f.side->vertices) {
            poll(check,i);
            const double w=f.side->weights[i++];
            const Id a=index(f.a,v);
            auto q=eval(f.rate,v);
            if (f.type=="transfer") {
                const Id b=index(f.b,v);
                const double amount=q.number*w;
                residual[a]+=amount;
                residual[b]-=amount;
                exchange[f.a]-=amount;
                exchange[f.b]+=amount;
                derivatives(a,v,q,w);
                derivatives(b,v,q,-w);
                contactPower(f,v,w,q,recover);
            } else {
                if (f.type=="robin") {
                    const auto k=eval(f.coefficient,v);
                    if (k.number<0) throw coupled_detail::InvalidTrial("Negative Robin coefficient.");
                    const double delta=q.number-x[a];
                    for (Id j=0;j<count;++j)
                        q.derivative[j]=k.derivative[j]*delta+k.number*(q.derivative[j]-(j==f.a?1:0));
                    q.number=k.number*delta;
                }
                residual[a]-=w*q.number;
                derivatives(a,v,q,-w);
            }
        }
    }

#include "high_order.inc"

    // For IDAS the derivative and its multiplier are independent inputs.
    // The original constant-step methods continue to form their own differences.
    std::vector<double> assemble(bool matrix,bool recover=false,StateView rate={},double cj=0) {
        jacobian=matrix;
        residual=Vector::Zero(size);
        std::fill(exchange.begin(),exchange.end(),0);
        entries.clear();
        if (recover) for (Id j=0;j<count;++j) {
            std::fill(out.sources[j].begin(),out.sources[j].end(),0.);
            out.fields[j].jouleBulk=out.fields[j].jouleContact=0;
        }
        const auto weights=step?timeWeights(dt,step>1 && time->method==TimeMethod::BDF2):TimeWeights{};
        if (higher) assembleHigher(recover,rate,cj,weights);
        else assembleLumped(recover,rate,cj,weights);
        if (recover) for (Id j=0;j<count;++j) {
            long double produced=0;
            const auto& b=blocks[j];
            const auto& cells=b.support->elements;
            for (Id i=0;i<cells.size();++i) {
                finite(out.sources[j][i]);
                produced+=out.sources[j][i]*(b.space?b.space->elements[i].measure:cells[i].measure);
            }
            out.integrals[j]=double(produced);
            finite(out.integrals[j]);
            finite(out.fields[j].jouleBulk); finite(out.fields[j].jouleContact);
        }
        return residualNorms(matrix);
    }

    void assembleLumped(bool recover,StateView rate,double cj,const TimeWeights& weights) {
        for (Id j=0;j<count;++j) {
            const auto& b=blocks[j];
            elements(j,recover);
            if (!rate.empty()) {
                for (Id i=0;i<b.mass.size();++i) {
                    const auto row=b.offset+i;
                    residual[row]+=b.mass[i]*rate[row];
                    entry(row,row,b.mass[i]*cj);
                }
            } else if (step) for (Id i=0;i<b.mass.size();++i) {
                const auto row=b.offset+i;
                const double v=weights.a*(x[row]-prev[row])-weights.b*(prev[row]-older[row]);
                residual[row]+=b.mass[i]*v;
                entry(row,row,b.mass[i]*weights.a);
            }
        }
        reactionSources(recover);
        for (const auto& f:faces) surface(f,recover);
    }

    std::vector<double> residualNorms(bool matrix) {
        std::vector<double> norms(count);
        for (Id j=0;j<count;++j) {
            const auto& b=blocks[j];
            for (Id i=0;i<b.mass.size();++i) {
                const auto row=b.offset+i;
                finite(residual[row]);
                if (!fixed[row]) norms[j]=std::hypot(norms[j],residual[row]);
                else if (matrix) {
                    if (entries.size()>=bytes/96) throw std::length_error("Domain Jacobian exceeds the memory budget.");
                    entries.emplace_back(int(row),int(row),1.);
                }
            }
            finite(exchange[j]); finite(norms[j]);
        }
        return norms;
    }

    double convergence(const std::vector<double>& norms) const {
        double ratio=0;
        for (Id j=0;j<count;++j) {
            const auto target=opt.absoluteTolerance+opt.tolerance*scales[j];
            need(target>0 && std::isfinite(target),"Invalid domain tolerance.");
            ratio=std::max(ratio,norms[j]/target);
        }
        finite(ratio);
        return ratio;
    }
    // For a field initially at equilibrium, the incoming load only appears
    // in the first Newton correction. Estimate its scale from the unsigned
    // local contributions, before cancellation in the assembled Jacobian.
    void scaleDormant(const Vector& direction,const std::vector<double>& norms) {
        if (out.iterations || !opt.scales.empty() ||
            std::none_of(norms.begin(),norms.end(),[&](double n){return n<=opt.absoluteTolerance;})) return;
        Vector loads=Vector::Zero(size);
        for (const auto& e:entries) loads[e.row()]+=std::abs(e.value()*direction[e.col()]);
        for (Id j=0;j<count;++j) if (norms[j]<=opt.absoluteTolerance) {
            const auto& b=blocks[j];
            const auto reference=loads.segment(b.offset,b.mass.size()).stableNorm();
            finite(reference);
            if (reference>0) scales[j]=std::max(norms[j],reference);
        }
    }

    // A vanishing residual alone also describes an arbitrary constant on
    // an insulated island. Detect a free common shift in each connected
    // block, including an entire pair of layers joined only by transfer.
    void checkAnchors() const {
        if (time && std::all_of(blocks.begin(),blocks.end(),[](const Block& b){
            return std::all_of(b.mass.begin(),b.mass.end(),[](double m){return m>0;});
        })) return;
        std::vector<Id> parent(size);
        std::iota(parent.begin(),parent.end(),Id(0));
        auto root=[&](Id i){
            while (parent[i]!=i) { parent[i]=parent[parent[i]]; i=parent[i]; }
            return i;
        };
        Vector sum=Vector::Zero(size),magnitude=Vector::Zero(size);
        for (const auto& e:entries) {
            const Id i=root(e.row()),j=root(e.col());
            if (i!=j) parent[i]=j;
            sum[e.row()]+=e.value();
            magnitude[e.row()]+=std::abs(e.value());
        }
        std::vector<bool> anchored(size);
        for (Id i=0;i<size;++i) {
            poll(check,i);
            if (std::abs(sum[i])>64*std::numeric_limits<double>::epsilon()*magnitude[i]) anchored[root(i)]=true;
        }
        for (Id i=0;i<size;++i) if (i==parent[i] && !anchored[i])
            throw std::invalid_argument("Unanchored domain block. Supply a reference condition or storage.");
    }

    // Algebraic kinetics must determine the local algebraic variables.
    // With nodal quadrature, their common positive mass factor cancels.
    void checkConstraints() {
        if (std::none_of(blocks.begin(),blocks.end(),[](const Block& b){return b.algebraic;})) return;
        jacobian=true;
        std::array<Id,16> active{};
        Eigen::MatrixXd local;
        for (Id v=0;v<mesh.vertices.size();++v) {
            poll(check,v);
            Id n=0;
            for (Id j=0;j<count;++j)
                if (blocks[j].algebraic && blocks[j].support->local[v]!=none) active[n++]=j;
            if (!n) continue;
            local.resize(n,n);
            for (Id i=0;i<n;++i) {
                // Kinetics uses one formula irrespective of material.
                const auto& law=blocks[active[i]].laws.front().law.source;
                std::array<Sample,16> values{},partials{};
                for (auto col:law.inputs()) values[col].value=x[index(col,v)];
                law.evaluate(mesh.vertices[v],now,{values.data(),count},{partials.data(),count});
                for (Id j=0;j<n;++j) local(i,j)=partials[active[j]].value;
                const auto scale=local.row(i).cwiseAbs().maxCoeff();
                if (scale>0) local.row(i)/=scale;
            }
            if (!local.fullPivLu().isInvertible())
                throw std::invalid_argument("Singular local algebraic constraints at mesh vertex "+std::to_string(v+1)+".");
        }
    }

    void newton(bool projection=false) {
        auto evaluate=[&](bool matrix) {
            auto norms=assemble(matrix);
            // The initial consistency test is local, even on a micron-scale
            // element where the integrated residual may be below atol.
            if (projection) for (Id j=0;j<count;++j) {
                const auto& b=blocks[j];
                if (!b.algebraic) continue;
                norms[j]=0;
                for (Id i=0;i<b.mass.size();++i)
                    norms[j]=std::max(norms[j],std::abs(residual[b.offset+i]/b.testWeight[i]));
                finite(norms[j]);
            }
            return norms;
        };
        out.history.clear(); out.iterations=out.backtracks=0;
        std::vector<double> meritScale;
        auto merit=[&](const auto& norms){
            double m=0;
            for (Id j=0;j<count;++j) m=std::hypot(m,norms[j]/meritScale[j]);
            return m;
        };
        for (;;) {
            poll(check);
            const auto norms=evaluate(true);
            if (!out.iterations) {
                const double largest=*std::max_element(norms.begin(),norms.end());
                scales=opt.scales.empty()?norms:opt.scales;
                for (auto& v:scales) if (!v) v=opt.absoluteTolerance>0?opt.absoluteTolerance:std::max(1.,largest);
                if (projection) for (Id j=0;j<count;++j) if (blocks[j].algebraic) scales[j]=1.;
                meritScale=scales;
                if (opt.scales.empty()) for (auto& v:meritScale) v=std::max(v,largest);
            }
            const auto err=convergence(norms);
            out.history.push_back(err*opt.tolerance);
            if (err<=1) { checkAnchors(); checkConstraints(); return; }
            need(out.iterations<opt.maxIterations,"Domain Newton iteration limit reached.");
            const double before=merit(norms);
            Sparse jac(size,size);
            jac.setFromTriplets(entries.begin(),entries.end());
            Vector rhs=-residual;
            for (Id i=0;i<size;++i) if (fixed[i]) rhs[i]=0;
            const auto direction=coupled_detail::solveLinear(jac,std::move(rhs),bytes-96*entries.size(),
                                                              study.limits.maxIterations,check);
            if (!projection) scaleDormant(direction,norms);
            const Vector base=x;
            bool accepted=false;
            double alpha=opt.relaxation;
            for (Id k=0;k<=opt.maxBacktracks;++k) {
                poll(check);
                if (k) { ++out.backtracks; alpha*=0.5; }
                x=base+alpha*direction;
                try {
                    const auto after=evaluate(false);
                    if (convergence(after)<=1 || merit(after)<=before*(1-1.e-4*alpha)) {
                        accepted=true; break;
                    }
                } catch (const coupled_detail::InvalidTrial&) {
                    // A trial outside the physical domain can be damped.
                }
            }
            need(accepted,"Domain Newton line search failed.");
            ++out.iterations;
        }
    }

    void save(bool last,StateView rate={}) {
        const auto norms=assemble(false,last,rate);
        const bool initial=time && !step && rate.empty();
        TimeFrame frame;
        frame.time=now;
        frame.iterations=out.iterations;
        frame.backtracks=out.backtracks;
        frame.exchange=exchange;
        for (Id j=0;j<count;++j) {
            const auto& b=blocks[j];
            const auto n=b.mass.size();
            auto& r=out.fields[j];
            long double stored=0,defect=0;
            if (last) r.reactions.assign(n,0);
            for (Id i=0;i<n;++i) {
                const Id row=b.offset+i;
                stored+=(b.space?b.storage[i]:b.mass[i])*x[row];
                if (fixed[row]) {
                    if (last) r.reactions[i]=residual[row];
                } else defect-=residual[row];
                if (initial && b.algebraic)
                    need(std::abs(residual[row]/(b.space?b.testWeight[i]:b.support->weights[i]))<=opt.absoluteTolerance+opt.tolerance,
                         "Provide consistent initial values for algebraic state '"+b.field->name+"'.");
            }
            finite(double(stored)); finite(double(defect));
            if (time) {
                frame.values.emplace_back(x.data()+b.offset,x.data()+b.offset+n);
                frame.stored.push_back(double(stored));
                frame.balance.push_back(initial?0:double(defect));
            }
            if (last) {
                r.values.assign(x.data()+b.offset,x.data()+b.offset+n);
                r.iterations=out.iterations;
                r.balance=double(defect); r.residual=norms[j];
                r.cellSource=out.sources[j]; r.integratedSource=out.integrals[j];
            }
        }
        if (time) result.frames.push_back(std::move(frame));
    }
    void seed(const std::vector<std::vector<double>>& values) {
        if (values.empty()) return;
        need(values.size()==count,"Initial state requires one array per real coordinate.");
        for (Id j=0;j<count;++j) {
            const auto& b=blocks[j];
            need(values[j].size()==b.mass.size(),"Initial state does not match the field support.");
            for (Id i=0;i<values[j].size();++i) {
                finite(values[j][i]);
                x[b.offset+i]=values[j][i];
            }
        }
        prescribe();
        prev=older=x;
    }
    // Prolongation preserves differential states but need not satisfy a
    // nonlinear constraint on the new mesh. Solve the algebraic rows at the
    // restart instant while holding the transferred dynamic DOFs fixed.
    void projectConstraints() {
        bool needed=false;
        const auto prescribed=fixed;
        for (const auto& b:blocks) for (Id i=0;i<b.mass.size();++i) {
            const auto row=b.offset+i;
            if (b.mass[i]>0) fixed[row]=true;
            else if (!fixed[row]) needed=true;
        }
        if (needed) {
            newton(true);
            result.iterations+=out.iterations;
            result.backtracks+=out.backtracks;
            prev=older=x;
        }
        fixed=prescribed;
    }

    TransientSolution run(const std::vector<std::vector<double>>& initial={},bool restarting=false) {
        prepare();
        seed(initial);
        if (!time) {
            newton();
            result.iterations=out.iterations;
            result.backtracks=out.backtracks;
            save(true);
        } else {
            checkConstraints();
            if (higher && restarting && !initial.empty()) projectConstraints();
            save(false);
            for (step=1;step<=result.steps;++step) {
                const double t=step==result.steps?time->end:std::fma(double(step),dt,time->start);
                need(t>now,"Time step is too small at this precision.");
                now=t;
                prescribe();
                newton();
                result.iterations+=out.iterations;
                result.backtracks+=out.backtracks;
                if (step==result.steps || step%time->saveEvery==0) save(step==result.steps);
                older.swap(prev); prev=x;
            }
        }
        poll(check);
        return std::move(result);
    }
};
} // namespace

#include "advanced.inc"

TransientSolution solveDomains(const Model& model,const SystemStudy& study,
                               std::optional<TimeOptions> time,const Check& check) {
    need(!model.name.empty(),"Missing domain model name.");
    const auto& c=named(model.components,study.component);
    if (check) check();
    if (c.mesh.cells.size()>study.limits.maxCells || c.mesh.vertices.size()>study.limits.maxBytes/sizeof(Point))
        throw std::length_error("Domain cell or memory budget exceeded.");
    if (std::any_of(c.fields.begin(),c.fields.end(),[](const Field& f){
        return f.type!=FieldType::Real || f.width!=1;
    })) {
        const auto expanded=expandCoordinates(c,study);
        return Engine(expanded.component,expanded.study,time,check).run();
    }
    return Engine(c,study,time,check).run();
}
} // namespace penta::mp
