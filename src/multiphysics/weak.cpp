#include "penta/weak.hpp"
#include "penta/expression.hpp"
#include "penta/interfaces.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id=std::size_t;
using Data=std::span<const double>;
using Buffer=std::span<double>;
using Entries=std::vector<JacobianEntry>;
constexpr Id none=noDomainIndex;
constexpr Id stride=5; // value, three spatial derivatives and rate
constexpr Id maxSymbols=128; // same bound as Expression
constexpr Id maxFields=(maxSymbols-4)/stride;

void need(bool valid,const char* message) {
    if (!valid) throw std::invalid_argument(message);
}
void poll(const Check& check,Id index) {
    if(check && index%128==0) check();
}
double finite(double x) {
    if(!std::isfinite(x)) throw std::domain_error("Nonfinite weak form value or derivative.");
    return x;
}
template<class Container> Id findName(const Container& elements,const std::string& name) {
    const auto where=std::find_if(elements.begin(),elements.end(),[&](auto& e){return e.name==name;});
    if(where==elements.end()) throw std::invalid_argument("Unknown weak form field '"+name+"'.");
    return static_cast<Id>(where-elements.begin());
}
void position(Buffer symbols,const Point& p,double t) {
    std::copy(p.begin(),p.end(),symbols.begin());
    symbols[3]=t;
}

struct BoundProperty {
    Id input;
    WeakProperty law;
};
struct Term {
    Id field, support;
    std::array<std::optional<Expression>,4> formulas;
    std::vector<Id> fields, properties;
    bool uses(Id symbol) const {
        for(auto& f:formulas) if(f && f->uses(symbol)) return true;
        return false;
    }
};
struct Constraint {
    Expression expr;
    std::vector<Id> indices;
    Id field;
};

// Test functions are P1 on all supports. Region traces and surface
// fields share the same physical tangential basis on a facet. A global
// variable has a single constant basis function there and in the bulk.
struct Stencil {
    std::array<Id,4> rows{};
    int n=0;
    double value(const BasisPoint& q,int j) const {return n==1 ? 1. : q.values[j];}
    double gradient(const BasisPoint& q,int j,int d) const {return n==1 ? 0. : q.gradients[j][d];}
    void gather(const BasisPoint& q,Data state,Data rate,Buffer args) const {
        std::fill(args.begin(),args.end(),0.);
        for(int j=0;j<n;++j) {
            const double u=state[rows[j]];
            args[0]+=u*value(q,j);
            for(int k=0;k<3;++k) args[k+1]+=u*gradient(q,j,k);
            if(!rate.empty()) args[4]+=rate[rows[j]]*value(q,j);
        }
    }
    // Differentiate u, grad u, u_t in this trial direction.
    double chain(const BasisPoint& q,int j,Data partials,double alpha) const {
        double sum=value(q,j)*(partials[0]+alpha*partials[4]);
        for(int d=0;d<3;++d) sum+=gradient(q,j,d)*partials[d+1];
        return sum;
    }
};

bool covers(const Domain& field,const Domain& support,const DomainElement& face) {
    if(field.location==support.location)
        return field.elementOf.at(face.parent)!=none;
    if(field.location!=Entity::Region) return false;
    for(Id cell:face.owners) if(cell!=none && field.elementOf.at(cell)!=none) return true;
    return false;
}

// domainSupport requires named selections on surfaces. Allow the
// complete boundary/interface without modifying the host component.
Space supportSpace(const Component& c, Entity location,const std::string& selection,
                   const Check& check) {
    need(location==Entity::Region || location==Entity::Boundary || location==Entity::Interface,
         "Weak form integration requires region, boundary or interface support.");
    if(location!=Entity::Region && selection.empty()) {
        Component aux;
        aux.mesh=c.mesh;
        aux.lengthUnit=c.lengthUnit;
        aux.thickness=c.thickness;
        aux.selections.push_back({"all_facets",location,{},{}});
        return buildSpace(c,domainSupport(aux,location,"all_facets",check),1,check);
    }
    return buildSpace(c,domainSupport(c,location,selection,check),1,check);
}
} // namespace

struct WeakSystem::Impl {
    std::vector<Space> extra;
    std::vector<Term> terms;
    std::vector<BoundProperty> properties;
    std::vector<Constraint> constraints;
    std::vector<double> base;
    std::vector<unsigned char> fixed;
    Id begin=0, material=0, budget=0;
    int degree=0;

    const Space& space(const WeakSystem& sys,Id id) const {
        return id<sys.spaces.size()? sys.spaces[id] : extra.at(id-sys.spaces.size());
    }
    Id symbol(Id field) const { return begin+stride*field; }
    Stencil stencil(const WeakSystem& sys,Id field,const Domain& support,const DomainElement& e) const {
        const auto start=sys.offsets[field];
        const auto& d=sys.spaces[field].domain;
        if(!d.corners) return {{start},1};
        need(covers(d,support,e),"Weak term references an unavailable field or trace on its support.");
        Stencil a;
        a.n=support.corners;
        for(int j=0;j<a.n;++j) {
            const Id vertex=support.vertices[e.cell.nodes[j]];
            const Id local=d.local.at(vertex);
            need(local!=none,"Missing weak form trace node.");
            a.rows[j]=start+local;
        }
        return a;
    }

    void prescribe(const WeakSystem& sys,double time,Buffer values,const Check& check) const {
        if(constraints.empty()) return;
        std::vector<double> passive(base.begin(),base.begin()+begin);
        std::vector<unsigned char> set(values.size());
        for(auto& bc:constraints) {
            const auto& coords=sys.spaces[bc.field].points;
            Id count=0;
            for(auto i:bc.indices) {
                poll(check,count++);
                position(passive,coords.at(i-sys.offsets[bc.field]),time);
                const double v=bc.expr.evaluate(passive);
                need(!set[i] || v==values[i],"Conflicting fixed values at a shared weak form node.");
                values[i]=v;
                set[i]=1;
            }
        }
    }

    void evaluate(const WeakSystem& sys,double time,Data state,Data velocity,double alpha,
                  Buffer out,Entries* jac,Data direction,const Check& check) const;
};

WeakSystem::WeakSystem(const Component& c,const WeakPlan& plan,const Check& check) {
    if(check) check();
    const auto n=plan.fields.size();
    const auto& limits=plan.limits;
    need(n && n<=maxFields && !plan.terms.empty() && plan.terms.size()<=512 &&
         plan.fixed.size()<=512 && plan.properties.size()<=maxSymbols &&
         plan.parameters.size()<=maxSymbols &&
         4+stride*n+plan.parameters.size()+plan.properties.size()<=maxSymbols,
         "Invalid weak form size. Use up to 128 symbols and 512 terms or conditions.");
    need(plan.degree>=1 && plan.degree<=12,"Use quadrature degree 1 through 12.");
    need(c.mesh.dimension==2 || c.mesh.dimension==3,"Expected a planar or spatial weak form mesh.");
    need(!c.mesh.cells.empty() && c.mesh.cells.size()<=limits.maxCells &&
         c.mesh.vertices.size()<=limits.maxDofs && limits.maxBytes,
         "Weak form mesh exceeds configured limits.");
    need(c.mesh.midpoints.empty(),"Use straight triangles or tetrahedra for weak forms.");
    finite(plan.startTime);
    auto code=std::make_shared<Impl>();
    code->degree=plan.degree;
    code->budget=limits.maxBytes;
    auto charge=[&](Id count,Id bytes){
        if(count>code->budget/bytes) throw std::length_error("Weak form storage limit reached.");
        code->budget-=count*bytes;
    };
    using Key=std::pair<Entity,std::string>;
    std::map<Key,Id> supports;
    auto prepare=[&](Entity location,const std::string& selection) {
        const Id rows=location==Entity::Region?c.mesh.cells.size():
                      location==Entity::Boundary?c.mesh.boundary.size():c.mesh.interfaces.size();
        charge(c.mesh.vertices.size(),sizeof(Point)*2+sizeof(Id)*2+sizeof(double)*2);
        charge(rows,sizeof(DomainElement)+sizeof(SpaceElement)+sizeof(Id));
        return supportSpace(c,location,selection,check);
    };
    std::vector<std::string> names{"x","y","z","t"};
    code->base.resize(4);
    for(auto& p:plan.parameters) {
        names.push_back(p.name);
        code->base.push_back(finite(p.value*parseUnit(p.unit.empty()?"1":p.unit).scale));
    }
    code->begin=names.size();
    const auto passive=names;
    spaces.reserve(n);
    offsets.reserve(n+1);
    offsets.push_back(0);
    for(Id i=0;i<n;++i) {
        const auto& f=plan.fields[i];
        if(!f.unit.empty()) need(parseUnit(f.unit).scale==1,"Weak field units must be coherent SI.");
        for(auto suffix:{"","_x","_y","_z","_t"}) names.push_back(f.name+suffix);
        auto& s=spaces.emplace_back();
        if(!f.global) {
            s=prepare(f.location,f.selection);
            supports.try_emplace(Key{f.location,f.selection},i);
        } else need(f.selection.empty() && f.location==Entity::Region,
                  "Global coordinates do not take a selection or surface.");
        const Id size=f.global ? 1 : s.points.size();
        need(size && size<=limits.maxDofs-initial.size(),"Weak form DOF limit reached.");
        charge(size,9*sizeof(double));
        Expression expr(f.initial.empty()?"0":f.initial,passive);
        if(f.global) need(!expr.uses(0) && !expr.uses(1) && !expr.uses(2),
                          "Global initial state must be independent of position.");
        for(Id j=0;j<size;++j) {
            poll(check,j);
            position(code->base,f.global?Point{}:s.points[j],plan.startTime);
            initial.push_back(expr.evaluate(code->base));
            weights.push_back(f.global?1.:s.weights[j]);
        }
        offsets.push_back(initial.size());
    }
    code->material=names.size();
    for(auto& prop:plan.properties) {
        auto pos=std::find(names.begin(),names.begin()+code->material,prop.input);
        need(pos!=names.begin()+code->material && bool(prop.evaluate),
             "A material property requires a valid input field, coordinate or parameter and an evaluator.");
        const auto i=static_cast<Id>(pos-names.begin());
        need(i<code->begin || (i-code->begin)%stride==0,"A material input must be a value.");
        code->properties.push_back({i,prop});
        names.push_back(prop.name);
    }
    code->base.resize(names.size());
    auto support=[&](Entity location,const std::string& selection) {
        auto [it,fresh]=supports.try_emplace(Key{location,selection},n+code->extra.size());
        if(fresh) code->extra.push_back(prepare(location,selection));
        return it->second;
    };
    std::vector<bool> equation(n);
    for(auto& src:plan.terms) {
        if(check) check();
        auto& term=code->terms.emplace_back();
        term.field=findName(plan.fields,src.field);
        term.support=support(src.location,src.selection);
        equation[term.field]=true;
        bool any=false;
        for(int d=0;d<4;++d) {
            const auto& formula=d?src.gradient[d-1]:src.value;
            if(formula.empty()) continue;
            if(d>c.mesh.dimension || (d && plan.fields[term.field].global)) {
                need(formula=="0","A weak term has a gradient outside the test space.");
                continue;
            }
            term.formulas[d].emplace(formula,names);
            any=true;
        }
        need(any,"Empty weak form term.");
        for(Id k=0;k<code->properties.size();++k)
            if(term.uses(code->material+k)) term.properties.push_back(k);
        for(Id f=0;f<n;++f) {
            const auto idx=code->symbol(f);
            bool uses=false;
            for(Id d=0;d<stride;++d) if(term.uses(idx+d)) {
                need(!d || d==4 || (!plan.fields[f].global && d<=Id(c.mesh.dimension)),
                     "A weak term references an unavailable gradient component.");
                uses=true;
            }
            for(auto k:term.properties) if(code->properties[k].input==idx) uses=true;
            if(uses) term.fields.push_back(f);
        }
        // Reject out-of-domain references at compile time, before calling
        // a solver. Coverage by incident volume cells is required on a trace.
        const auto& domain=code->space(*this,term.support).domain;
        for(Id i=0;i<domain.elements.size();++i) {
            poll(check,i);
            const auto& e=domain.elements[i];
            code->stencil(*this,term.field,domain,e);
            for(auto f:term.fields) code->stencil(*this,f,domain,e);
        }
    }
    need(std::all_of(equation.begin(),equation.end(),[](bool has){return has;}),
         "Supply a weak equation for each coordinate.");
    code->fixed.resize(initial.size());
    for(auto& bc:plan.fixed) {
        const auto f=findName(plan.fields,bc.field);
        need(!plan.fields[f].global,"Global conditions use integral weak rows.");
        const auto& loc=spaces[f].domain.local;
        std::vector<Id> rows;
        if(bc.location==Entity::Vertex) {
            const auto& selection=c.selections.at(findName(c.selections,bc.selection));
            need(selection.entity==Entity::Vertex,"Expected vertex selection.");
            rows=select(c.mesh,selection,check);
        } else {
            const auto& d=code->space(*this,support(bc.location,bc.selection)).domain;
            for(Id i=0;i<d.elements.size();++i) {
                poll(check,i);
                code->stencil(*this,f,d,d.elements[i]);
            }
            rows=d.vertices;
        }
        need(!rows.empty(),"Empty fixed support.");
        charge(rows.size(),sizeof(Id));
        Id count=0;
        for(auto& v:rows) {
            poll(check,count++);
            need(loc.at(v)!=none,"A prescribed vertex is outside its field support.");
            v=offsets[f]+loc[v];
            code->fixed[v]=1;
        }
        code->constraints.push_back({Expression(bc.value,passive),std::move(rows),f});
    }
    for(Id i=0;i<initial.size();++i) if(code->fixed[i]) fixedRows.push_back(i);
    code->prescribe(*this,plan.startTime,initial,check);
    program=std::move(code);
}

void WeakSystem::Impl::evaluate(const WeakSystem& sys,double time,Data state,Data velocity,
                               double alpha,Buffer out,Entries* jac,Data direction,
                               const Check& check) const {
    if(check) check();
    const Id n=fixed.size();
    const bool action=!direction.empty();
    const bool tangent=action || jac;
    need(state.size()==n && out.size()==n && (!action || direction.size()==n) &&
         (velocity.empty() || velocity.size()==n),"Invalid weak form state, rate or output size.");
    finite(time); finite(alpha);
    for(auto v:state) finite(v);
    for(auto v:velocity) finite(v);
    for(auto v:direction) finite(v);

    std::vector<double> residual(n);
    prescribe(sys,time,residual,check);
    if(jac) jac->clear();
    auto add=[&](Id row,Id col,double value){
        if(value==0) return;
        if(action) residual[row]+=value*direction[col];
        else {
            if(jac->size()>=budget/sizeof(JacobianEntry)/2)
                throw std::length_error("Weak form Jacobian exceeds the configured storage limit.");
            jac->push_back({row,col,finite(value)});
        }
    };
    for(auto row:sys.fixedRows) {
        residual[row]=action?0:state[row]-residual[row];
        if(tangent) add(row,row,1.);
    }
    auto args=base;
    std::array<double,maxSymbols> materialSlope{};
    std::array<Stencil,maxFields> trial;
    std::array<std::array<double,maxSymbols>,4> derivative;
    for(const auto& term:terms) {
        const auto& s=space(sys,term.support);
        const auto& dom=s.domain;
        const auto dim=dom.dimension;
        const auto& rule=quadrature(dom.corners-1,degree);
        for(Id e=0;e<s.elements.size();++e) {
            poll(check,e);
            const auto& el=dom.elements[e];
            const auto test=stencil(sys,term.field,dom,el);
            for(auto f:term.fields) trial[f]=stencil(sys,f,dom,el);
            // Accumulate the maximum 4x4 local block over quadrature
            // before emitting triplets. The matrix-free path applies it
            // while the element is resident, with no global Jacobian.
            std::array<std::array<double,16>,maxFields> local;
            if(tangent) for(auto f:term.fields) local[f].fill(0.);
            for(const auto& pt:rule) {
                const auto q=evaluateSpace(s.elements[e],pt.bary);
                const double w=q.measure*pt.weight;
                position(args,q.point,time);
                for(auto f:term.fields)
                    trial[f].gather(q,state,velocity,Buffer(args).subspan(symbol(f),stride));
                for(auto k:term.properties) {
                    const auto& prop=properties[k];
                    const auto [v,d]=prop.law.evaluate(q.point,time,args[prop.input]);
                    args[material+k]=finite(v);
                    if(tangent) materialSlope[k]=finite(d);
                }

                for(int d=0;d<=dim;++d) if(term.formulas[d]) {
                    const auto& fn=*term.formulas[d];
                    auto partials=tangent?Buffer(derivative[d]).first(args.size()):Buffer{};
                    const double value=fn.evaluate(args,partials,begin,args.size());
                    if(tangent) for(auto k:term.properties)
                        if(properties[k].input>=begin)
                            partials[properties[k].input]+=partials[material+k]*materialSlope[k];
                    for(int i=0;i<test.n;++i) {
                        const Id row=test.rows[i];
                        if(fixed[row]) continue;
                        const double factor=w*(d?test.gradient(q,i,d-1):test.value(q,i));
                        if(!action) residual[row]+=factor*value;
                        if(tangent) for(auto f:term.fields) {
                            const auto& basis=trial[f];
                            const auto part=partials.subspan(symbol(f),stride);
                            for(int j=0;j<basis.n;++j)
                                local[f][4*i+j]+=factor*basis.chain(q,j,part,alpha);
                        }
                    }
                }
            }
            if(tangent) for(int i=0;i<test.n;++i) if(!fixed[test.rows[i]])
                for(auto f:term.fields) for(int j=0;j<trial[f].n;++j)
                    add(test.rows[i],trial[f].rows[j],local[f][4*i+j]);
        }
    }
    for(auto x:residual) finite(x);
    std::copy(residual.begin(),residual.end(),out.begin());
}

void WeakSystem::assemble(double time,Data state,Data velocity,double alpha,Buffer out,
                          Entries* jac,const Check& check) const {
    program->evaluate(*this,time,state,velocity,alpha,out,jac,{},check);
}
void WeakSystem::product(double time,Data state,Data velocity,double alpha,Data direction,
                         Buffer out,const Check& check) const {
    need(!direction.empty(),"Missing weak form tangent direction.");
    program->evaluate(*this,time,state,velocity,alpha,out,nullptr,direction,check);
}

} // namespace penta::mp
