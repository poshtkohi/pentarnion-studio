#include "penta/convergence.hpp"
#include "penta/estimation.hpp"
#include "penta/transfer.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <set>
#include <stdexcept>
#include <utility>

#include "mesh_controls.hpp"

namespace penta::mp {
namespace mesh_detail {
using Id=std::size_t;
using Blocks=std::vector<std::vector<double>>;
using Real=long double;

void require(bool ok,const char* message) {
    if (!ok) throw std::invalid_argument(message);
}
void poll(const Check& check,Id i=0) {
    if (check && i%512==0) check();
}
double checked(Real v) {
    if (!std::isfinite(double(v))) throw std::overflow_error("Nonfinite spatial metric.");
    return double(v);
}
template<class T> const T& named(const std::vector<T>& entries,const std::string& key) {
    const T* found=nullptr;
    for (const auto& e:entries) if (e.name==key) {
        require(!found,"Ambiguous spatial study name.");
        found=&e;
    }
    if (!found) throw std::invalid_argument("Unknown spatial study name '"+key+"'.");
    return *found;
}

void validate(const SpatialOptions& a,const SystemStudy& st) {
    require(!st.fields.empty() && st.fields.size()<=16 && !st.component.empty(),"Specify a component and study fields.");
    require(a.levels>=2 && a.levels<=12 && a.minLevels>=2 && a.minLevels<=a.levels,
            "Use 2 <= min_levels <= levels <= 12.");
    require(a.markFraction>0 && a.markFraction<=1,"Use 0 < mark_fraction <= 1.");
    require(a.rtol>=0 && a.fieldRtol>=0 && a.atol>=0 && a.fieldAtol>=0 &&
            std::isfinite(a.atol+a.rtol+a.fieldAtol+a.fieldRtol),"Spatial tolerances must be finite and nonnegative.");
    require(a.maxWork && st.limits.maxDofs && st.limits.maxCells && st.limits.maxBytes,
            "Spatial study limits must be positive.");
    require(a.indicator=="combined" || a.indicator=="residual" || a.indicator=="recovery" ||
            a.indicator=="jump","Choose combined, residual, jump or recovery marking.");
    const auto& q=a.quantity;
    require(q=="maximum" || q=="minimum" || q=="mean" || q=="integral" || q=="source" ||
            q=="joule_power" || q=="flux","Unknown mesh convergence quantity.");
    require((q=="flux")==!a.boundary.empty(),"Only flux requires a named boundary or interface.");
    std::set<std::string> names(st.fields.begin(),st.fields.end());
    require(names.size()==st.fields.size(),"Repeated spatial study field.");
    require(a.field.empty() || names.contains(a.field),"Monitor a field from this study.");
    for (const auto& n:a.indicatorFields)
        require(names.erase(n)==1,"Use distinct indicator_fields in this study.");
}

struct Block {
    Id offset,width;
    bool mark;
    Domain domain;
};
struct Layout {
    std::vector<Block> blocks;
    Id dofs=0,monitor=0;
    Layout(const Component& c,const SystemStudy& st,const SpatialOptions& a,const Check& check) {
        Id offset=0;
        for (const auto& key:st.fields) {
            const auto& f=named(c.fields,key);
            require(f.width && f.width<=16-offset,"At most 16 real coordinates can participate.");
            if (a.field==key) monitor=blocks.size();
            const bool use=a.indicatorFields.empty() ||
                std::find(a.indicatorFields.begin(),a.indicatorFields.end(),key)!=a.indicatorFields.end();
            auto domain=domainSupport(c,f.location,f.selection,check);
            dofs+=domain.points.size()*f.width;
            blocks.push_back({offset,f.width,use,std::move(domain)});
            offset+=f.width;
        }
        require(a.coordinate<blocks[monitor].width,"Spatial coordinate outside the chosen field.");
    }
};

// Resolve geometric boxes once. Do not silently add a child of an unselected
// parent when an edge midpoint happens to fall inside the original box.
Component nextComponent(const Component& c,const Refinement& r,const Check& check) {
    Component next=c;
    next.mesh=r.mesh;
    for (auto& s:next.selections) {
        if (!s.box || s.entity==Entity::Vertex || s.entity==Entity::Edge) continue;
        const auto& parents=s.entity==Entity::Region?r.cellParents:
                            s.entity==Entity::Boundary?r.boundaryParents:r.interfaceParents;
        const auto rows=select(c.mesh,s,check);
        s.inherited.clear();
        Id j=0;
        for (Id i=0;i<parents.size();++i) {
            poll(check,i);
            while (j<rows.size() && rows[j]<parents[i]) ++j;
            if (j<rows.size() && rows[j]==parents[i]) s.inherited.push_back(i);
        }
        require(!s.inherited.empty(),"A selected region or facet was lost during refinement.");
    }
    return next;
}

double metric(const Component& c,const Block& b,const Solution& u,const SpatialOptions& a,
              const std::string& name,const Check& check) {
    const auto& q=a.quantity;
    if (q=="maximum") return *std::max_element(u.values.begin(),u.values.end());
    if (q=="minimum") return *std::min_element(u.values.begin(),u.values.end());
    if (q=="mean") return average(b.domain,u.values,check);
    if (q=="integral") return integrate(b.domain,u.values,check);
    if (q=="source") return u.integratedSource;
    if (q=="joule_power") {
        require(named(c.fields,name).physics=="heat","Choose a heat field for joule_power.");
        return u.jouleBulk+u.jouleContact;
    }
    const auto location=named(c.selections,a.boundary).entity;
    require(b.domain.location==Entity::Region && (location==Entity::Boundary || location==Entity::Interface),
            "Use flux on a region field and a boundary or interface selection.");
    return outwardFlux(b.domain,domainSupport(c,location,a.boundary,check),u.flux,check);
}

// Exact integral of the square of a linear polynomial on a simplex.
// Summing squares over coordinates retains the Euclidean norm of a field
// without forming products in a possibly nonassociative algebra.
struct Norms { Real difference=0, current=0, previous=0; };
void accumulate(Norms& n,const Domain& d,const std::vector<double>& a,
                const std::vector<double>& b,const Check& check) {
    require(a.size()==d.points.size() && a.size()==b.size(),"Incompatible interlevel arrays.");
    Id row=0;
    for (const auto& e:d.elements) {
        poll(check,row++);
        Real x=0,y=0,z=0,xx=0,yy=0,zz=0;
        for (int j=0;j<d.corners;++j) {
            const auto i=e.cell.nodes[j];
            const Real p=a[i],q=b[i],r=p-q;
            x+=p; y+=q; z+=r; xx+=p*p; yy+=q*q; zz+=r*r;
        }
        const Real w=Real(e.measure)/(d.corners*(d.corners+1));
        n.current+=w*(x*x+xx);
        n.previous+=w*(y*y+yy);
        n.difference+=w*(z*z+zz);
    }
}
bool compare(SpatialLevel& h,const Layout& layout,const std::vector<Solution>& fields,
             const Blocks& projected,const SpatialOptions& a,const Check& check) {
    bool pass=true;
    for (const auto& b:layout.blocks) {
        Norms norm;
        if (!projected.empty()) for (Id i=b.offset;i<b.offset+b.width;++i)
            accumulate(norm,b.domain,fields.at(i).values,projected.at(i),check);
        const double diff=checked(std::sqrt(norm.difference/b.domain.measure));
        const double scale=checked(std::sqrt(std::max(norm.previous,norm.current)/b.domain.measure));
        const double relative=scale?diff/scale:0;
        h.rms.push_back(diff);
        h.relativeRms.push_back(relative);
        h.fieldChange=std::max(h.fieldChange,relative);
        pass=pass && diff<=a.fieldAtol+a.fieldRtol*scale;
    }
    return pass;
}

// Each indicator family has its own physical units. Normalise its energy
// before mixing processes, so a field in volts cannot drown out one in mol/m3.
std::vector<double> energy(const SpatialIndicators& data,const SpatialOptions& a) {
    std::vector<double> sum(data.jump.size());
    int families=0;
    const auto include=[&](const auto& v,const char* name) {
        if (a.indicator!="combined" && a.indicator!=name) return;
        const double peak=*std::max_element(v.begin(),v.end());
        if (!peak) return;
        Real energy=0;
        for (const auto x:v) { const auto y=x/peak; energy+=y*y; }
        for (Id i=0;i<v.size();++i) {
            const auto y=v[i]/peak;
            sum[i]+=double(y*y/energy);
        }
        ++families;
    };
    include(data.residual,"residual");
    include(data.jump,"jump");
    include(data.recovery,"recovery");
    if (families>1) for (auto& x:sum) x/=families;
    return sum;
}
void estimate(SpatialResult& r,const Layout& layout,const SpatialOptions& a,const Check& check) {
    r.scores.assign(r.component.mesh.cells.size(),0);
    for (const auto& b:layout.blocks) for (Id j=0;j<b.width;++j) {
        const bool monitored=&b==&layout.blocks[layout.monitor] && j==a.coordinate;
        if (!b.mark && !monitored) continue;
        const auto& field=r.solved.solution.final.fields.at(b.offset+j);
        auto data=estimateSpatial(b.domain,field,check);
        auto scores=energy(data,a);
        if (b.mark) for (Id k=0;k<scores.size();++k) {
            const auto owners=b.domain.elements[k].owners;
            const auto weight=scores[k]/b.width/(owners[1]==noDomainIndex?1:2);
            for (auto owner:owners) if (owner!=noDomainIndex) r.scores.at(owner)+=weight;
        }
        if (monitored) {
            r.residual=std::move(data.residual);
            r.jump=std::move(data.jump);
            r.recovery=std::move(data.recovery);
            for (auto& v:scores) v=std::sqrt(v);
            r.indicators=std::move(scores);
        }
    }
}

// A deterministic bulk criterion. A vanishing indicator does not constitute
// evidence of accuracy. Use one uniform comparison when no cells stand out.
std::vector<Id> mark(const std::vector<double>& score,const SpatialOptions& a) {
    std::vector<Id> order;
    if (!a.adaptive) return order;
    Real total=0;
    for (Id i=0;i<score.size();++i) if (score[i]>0) {
        order.push_back(i);
        total+=score[i];
    }
    std::stable_sort(order.begin(),order.end(),[&](Id i,Id j){return score[i]>score[j];});
    Real sum=0;
    Id n=0;
    while (n<order.size() && sum<total*a.markFraction) sum+=score[order[n++]];
    order.resize(n);
    return order;
}

bool append(SpatialResult& r,const Layout& layout,const SpatialOptions& a,
            const Blocks& reference,const Check& check) {
    const auto& fields=r.solved.solution.final.fields;
    const auto& b=layout.blocks[layout.monitor];
    SpatialLevel h;
    h.cells=r.component.mesh.cells.size();
    h.dofs=layout.dofs;
    h.quantity=checked(metric(r.component,b,fields.at(b.offset+a.coordinate),a,r.field,check));
    bool pass=compare(h,layout,fields,reference,a,check);
    if (!r.history.empty()) {
        const auto& previous=r.history.back();
        const double scale=std::max(std::abs(h.quantity),std::abs(previous.quantity));
        h.absolute=checked(std::abs(Real(h.quantity)-previous.quantity));
        h.relative=scale?h.absolute/scale:0;
        pass=pass && h.absolute<=a.atol+a.rtol*scale;
        // Successive uniform refinements halve h. There is no common
        // refinement ratio on a locally refined mesh.
        constexpr auto noise=64*std::numeric_limits<double>::epsilon();
        if (!a.adaptive && r.history.size()>=2 && h.relative>noise && previous.relative>noise) {
            h.rate=std::log2(previous.absolute)-std::log2(h.absolute);
            h.rateValid=true;
        }
    }
    r.history.push_back(std::move(h));
    return r.history.size()>=a.minLevels && pass;
}

// Project the final value for comparison. Only a stationary run may also
// warm-start from that value. Transients must start from their original data.
Blocks project(const Layout& coarse,const Layout& fine,const Refinement& r,
               const StudyResult& old,StudyPlan& plan,const Check& check) {
    Blocks reference;
    const bool transient=plan.fixed.has_value() || plan.adaptive.has_value();
    for (Id j=0;j<coarse.blocks.size();++j) {
        const auto& b=coarse.blocks[j];
        auto transfer=[&](const std::vector<double>& values){
            return transferP1(r,b.domain,fine.blocks[j].domain,values,check);
        };
        for (Id k=b.offset;k<b.offset+b.width;++k) {
            reference.push_back(transfer(old.solution.final.fields.at(k).values));
            if (transient && !plan.initial.empty()) plan.initial.at(k)=transfer(plan.initial.at(k));
        }
    }
    if (!transient) plan.initial=reference;
    return reference;
}
std::string budgetStatus(const std::length_error& e) {
    const std::string_view message=e.what();
    if (message.find("element limit")!=message.npos) return "element_limit";
    if (message.find("DOF limit")!=message.npos || message.find("vertex limit")!=message.npos) return "dof_limit";
    if (message.find("memory budget")!=message.npos || message.find("memory limit")!=message.npos)
        return "memory_limit";
    throw;
}
} // namespace

SpatialResult solveConvergence(const Model& model,const SystemStudy& study,const StudyPlan& original,
                               const SpatialOptions& a,const Check& check) {
    using namespace mesh_detail;
    validate(a,study);
    poll(check);
    const auto& c=named(model.components,study.component);
    const auto& limits=study.limits;
    if (c.mesh.cells.size()>limits.maxCells || c.mesh.vertices.size()>limits.maxDofs)
        throw std::length_error("Initial mesh exceeds the spatial element or vertex limit.");
    auto plan=original;
    SpatialResult r;
    r.field=a.field.empty()?study.fields.front():a.field;
    r.quantity=a.quantity;
    r.component=c;
    r.status="level_limit";
    Layout layout(c,study,a,check);
    Id work=0;
    const auto canSolve=[&](const Layout& next) {
        if (next.dofs>limits.maxDofs) r.status="dof_limit";
        else if (next.dofs>a.maxWork-work) r.status="work_limit";
        else {
            Real bytes=next.dofs*128.L;
            for (const auto& b:next.blocks)
                bytes+=b.domain.elements.size()*(640.L+96.L*b.width);
            if (bytes<=limits.maxBytes) return true;
            r.status="memory_limit";
        }
        return false;
    };
    if (!canSolve(layout)) throw std::length_error("Initial spatial solve exceeds "+r.status+".");
    r.solved=solveStudy(model,study,plan,check);
    work+=layout.dofs;
    Blocks reference;
    for (;;) {
        poll(check);
        estimate(r,layout,a,check);
        if (append(r,layout,a,reference,check)) {
            r.status="tolerance_reached";
            r.converged=true;
            break;
        }
        if (r.history.size()>=a.levels) break;
        if (r.component.mesh.cells.size()>=limits.maxCells) { r.status="element_limit"; break; }
        if (work>=a.maxWork) { r.status="work_limit"; break; }
        auto marked=mark(r.scores,a);
        r.history.back().marked=marked.empty()?r.component.mesh.cells.size():marked.size();
        try {
            auto refinement=refineMesh(r.component.mesh,marked,limits,check);
            auto next=nextComponent(r.component,refinement,check);
            Layout fine(next,study,a,check);
            if (!canSolve(fine)) break;
            reference=project(layout,fine,refinement,r.solved,plan,check);
            Model candidate{model.name,{}};
            candidate.components.push_back(std::move(next));
            auto solved=solveStudy(candidate,study,plan,check);
            work+=fine.dofs;
            r.solved=std::move(solved);
            r.component=std::move(candidate.components.front());
            layout=std::move(fine);
        } catch (const std::length_error& e) {
            r.status=budgetStatus(e);
            break;
        }
    }
    poll(check);
    return r;
}
} // namespace penta::mp
