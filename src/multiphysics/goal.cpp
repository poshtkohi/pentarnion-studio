#include "penta/goal.hpp"
#include "coupled_core.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace penta::mp {
GoalEstimate dualEstimate(const Model& model,const SystemStudy& st,const Discretization& space,
                          const std::vector<std::vector<double>>& lifted,
                          std::size_t coordinate,bool mean,const Check& check) {
    using namespace coupled_detail;
    using Id=std::size_t;
    if (check) check();
    const auto component=std::find_if(model.components.begin(),model.components.end(),
                                     [&](const auto& c){return c.name==st.component;});
    if (component==model.components.end() || coordinate>=lifted.size())
        throw std::invalid_argument("Unknown goal component or coordinate.");
    const auto& c=*component;
    Id n=0;
    for (const auto& v:lifted) {
        if (v.size()>st.limits.maxDofs-n) throw std::length_error("Goal enrichment exceeds the DOF limit.");
        n+=v.size();
    }
    if (!n || n>1000000 || n>st.limits.maxBytes/256)
        throw std::length_error("Adjoint memory budget exceeded.");
    std::vector<Triplet> entries;
    // Assemble the transpose directly. All omitted fixed columns have
    // known values and are accounted for separately in the goal.
    auto data=linearizeHigher(model,st,space,lifted,[&](Id i,Id j,double value) {
        if (i>=n || j>=n) throw std::invalid_argument("Invalid tangent layout.");
        if (entries.size()>=(st.limits.maxBytes-256*n)/96)
            throw std::length_error("Adjoint tangent memory budget exceeded.");
        entries.emplace_back(int(j),int(i),value);
    },check);
    if (data.state.size()!=n || data.residual.size()!=n || data.fixed.size()!=n)
        throw std::invalid_argument("Incorrect adjoint state size.");
    Sparse transpose(n,n);
    transpose.setFromTriplets(entries.begin(),entries.end());
    Vector gradient=Vector::Zero(n);
    const auto forBlocks=[&](auto fn) {
        Id k=0,offset=0;
        for (Id j=0;j<st.fields.size();++j) {
            const auto f=std::find_if(c.fields.begin(),c.fields.end(),[&](const auto& entry){return entry.name==st.fields[j];});
            if (f==c.fields.end()) throw std::invalid_argument("Unknown adjoint field.");
            auto d=domainSupport(c,f->location,f->selection,check);
            auto fe=space.localOrders.empty() || space.localOrders.at(j).empty()?
                buildSpace(c,d,space.orders.empty()?1:space.orders.at(j),check):
                buildSpace(c,d,space.localOrders.at(j),check);
            for (Id m=0;m<f->width;++m,++k) {
                if (lifted.at(k).size()!=fe.points.size()) throw std::invalid_argument("Goal support mismatch.");
                fn(fe,k,offset);
                offset+=fe.points.size();
            }
        }
    };
    forBlocks([&](const Space& fe,Id k,Id offset) {
        if (k==coordinate) for (Id i=0;i<fe.weights.size();++i)
            gradient[offset+i]=fe.weights[i]/(mean?fe.measure:1.);
    });
    auto rhs=gradient;
    for (Id i=0;i<n;++i) if (data.fixed[i]) rhs[i]=0;
    Vector z=Vector::Zero(n);
    if (rhs.squaredNorm()>0) z=solveLinear(transpose,std::move(rhs),st.limits.maxBytes-96*entries.size(),
                                          st.limits.maxIterations,check);
    GoalEstimate out;
    out.dofs=n;
    out.indicators.assign(c.mesh.cells.size(),0);
    long double correction=0;
    // Partition each assembled nodal contribution between incident elements.
    // The sum before taking absolute values is exactly the global correction.
    forBlocks([&](const Space& fe,Id k,Id offset) {
        std::vector<Id> multiplicity(fe.points.size());
        for (const auto& e:fe.elements) for (int j=0;j<e.count;++j) ++multiplicity.at(e.nodes[j]);
        for (Id row=0;row<fe.elements.size();++row) {
            if (check && row%256==0) check();
            const auto& e=fe.elements[row];
            const auto owners=fe.domain.elements[row].owners;
            for (int j=0;j<e.count;++j) {
                const Id node=e.nodes[j],i=offset+node;
                const double term=(gradient[i]*(data.state[i]-lifted[k][node])-z[i]*data.residual[i])/multiplicity[node];
                if (!std::isfinite(term)) throw std::overflow_error("Nonfinite goal contribution.");
                correction+=term;
                for (auto parent:owners) if (parent!=noDomainIndex)
                    out.indicators.at(parent)+=std::abs(term)/(owners[1]==noDomainIndex?1:2);
            }
        }
    });
    out.correction=double(correction);
    if (!std::isfinite(out.correction)) throw std::overflow_error("Nonfinite goal correction.");
    return out;
}
} // namespace penta::mp
