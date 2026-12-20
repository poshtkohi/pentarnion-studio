#include "mechanics_internal.hpp"

namespace penta::mp::solid_detail {
// A finite bulk compliance determines the pressure absolutely. At zero
// compliance a constant is undetermined only where every admissible virtual
// displacement has zero integrated dilatation (e.g. a fully confined body).
std::vector<Id> pressureGauges(const Support& supports,const Matrix& a) {
    std::vector<Id> first(supports.count,noDomainIndex);
    std::vector<bool> determined(supports.count,false);
    Vector total=Vector::Zero(supports.dofs),scale=total;
    for (int k=static_cast<int>(supports.dofs);k<a.cols();++k) {
        const Id body=supports.component[k-supports.dofs];
        if (first[body]==noDomainIndex) first[body]=k;
        for (Matrix::InnerIterator entry(a,k);entry;++entry) {
            if (Id(entry.row())<supports.dofs) {
                total[entry.row()]+=entry.value();
                scale[entry.row()]+=std::abs(entry.value());
            } else if (entry.value()!=0) determined[body]=true;
        }
    }
    // Some complete P2 vertex rows cancel to roundoff. Test the null
    // mode against the scale of the whole body, not each cancelled row.
    std::vector<double> peak(supports.count),action(supports.count);
    for (Id i=0;i<supports.frames.size();++i) {
        const auto& f=supports.frames[i];
        for (int k=0;k<f.nfree;++k) {
            const auto j=f.start+k;
            const Id body=supports.component[i];
            peak[body]=std::max(peak[body],scale[j]);
            action[body]=std::max(action[body],std::abs(total[j]));
        }
    }
    std::vector<Id> gauges;
    for (Id i=0;i<supports.count;++i) if (!determined[i] &&
            first[i]!=noDomainIndex && action[i]<=1e-12*peak[i])
        gauges.push_back(first[i]);
    return gauges;
}
void applyGauges(Matrix& a,Vector& rhs,const Vector& mass,const std::vector<Id>& gauges) {
    if (gauges.empty()) return;
    std::vector<bool> pin(a.cols(),false);
    const Id offset=rhs.size()-mass.size();
    for (Id i:gauges) {pin[i]=true; rhs[i]=0;}
    for (int k=0;k<a.cols();++k) for (Matrix::InnerIterator entry(a,k);entry;++entry)
        if (pin[k] || pin[entry.row()]) entry.valueRef()=0;
    for (Id i:gauges) a.coeffRef(i,i)=-mass[i-offset];
    a.makeCompressed();
}
// Convert the temporary algebraic pin to a zero volume mean. Integrate P1
// pressure on the *same* geometry as the P2 displacement, even on curves.
void centrePressure(Vector& state,const Support& supports,const std::vector<Id>& gauges,const Space& space) {
    if (gauges.empty()) return;
    std::vector<bool> active(supports.count,false);
    for (Id i:gauges) active[supports.component[i-supports.dofs]]=true;
    std::vector<double> integral(supports.count),volume(supports.count);
    for (const auto& e:space.elements) {
        const auto body=supports.component[e.nodes[0]];
        if (!active[body]) continue;
        const int d=e.geometry.dim;
        for (const auto& node:quadrature(d,5)) {
            const double w=node.weight*mapGeometry(e.geometry,node.bary).measure;
            volume[body]+=w;
            for (int i=0;i<=d;++i) integral[body]+=w*state[supports.dofs+e.nodes[i]]*node.bary[i];
        }
    }
    for (Id i=0;i<space.domain.points.size();++i) {
        const Id body=supports.component[i];
        if (active[body]) state[supports.dofs+i]-=integral[body]/volume[body];
    }
}
} // namespace penta::mp::solid_detail
