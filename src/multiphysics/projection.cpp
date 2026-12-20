#include "penta/projection.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace penta::mp {
namespace {
void require(bool b,const char* msg) {if (!b) throw std::invalid_argument(msg);}

// Child fractions are dyadic in reference space even on curved boundaries,
// where adding independently quadrature-estimated areas is not exact.
double fraction(int n,const std::array<Bary,10>& r) {
    auto d=[&](int i,int k){return r[i][k]-r[0][k];};
    if (n==2) return std::abs(d(1,1));
    auto det2=[&](int i,int j){return d(1,i)*d(2,j)-d(1,j)*d(2,i);};
    if (n==3) return std::abs(det2(1,2));
    return std::abs(d(3,1)*det2(2,3)-d(3,2)*det2(1,3)+d(3,3)*det2(1,2));
}

void checkPoint(const Geometry& parent,const Point& a,const Point& b) {
    for (int k=0;k<3;++k) {
        double scale=std::abs(b[k]);
        for (const auto& x:parent.nodes) scale=std::max(scale,std::abs(x[k]));
        require(std::abs(a[k]-b[k])<=1e-11*scale,
                "Mesh transfer requires matching nested geometry.");
    }
}
}
std::vector<double> transferSpace(const Refinement& r,const Space& coarse,const Space& fine,
                                  std::span<const double> values,const Check& check) {
    using Id=std::size_t;
    const auto& c=coarse.domain;
    const auto& f=fine.domain;
    require(c.location==f.location && c.dimension==f.dimension && c.corners==f.corners &&
        c.corners>=2 && c.corners<=4 && c.thickness==f.thickness && values.size()==coarse.points.size() &&
        !coarse.elements.empty() && !fine.elements.empty() && coarse.elements.size()==c.elements.size() &&
        fine.elements.size()==f.elements.size(),"Incompatible finite element transfer domains.");
    const bool identity=r.parents.empty();
    const auto& sources=f.location==Entity::Region?r.cellParents:
                        f.location==Entity::Boundary?r.boundaryParents:r.interfaceParents;
    std::vector<double> covered(c.elements.size());
    std::vector<double> result(fine.points.size(),std::numeric_limits<double>::quiet_NaN());
    for (Id row=0;row<fine.elements.size();++row) {
        if (check && !(row%256)) check();
        const auto& child=fine.elements[row];
        const auto& detail=f.elements.at(row);
        const Id parent=identity?detail.parent:sources.at(detail.parent);
        const Id index=c.elementOf.at(parent);
        require(index<coarse.elements.size(),"Refinement changed a field support.");
        const auto& ancestor=coarse.elements[index];
        require(child.order>=ancestor.order && child.count>=f.corners && child.count<=10 &&
            ancestor.count>=f.corners && ancestor.count<=10,"Expected nested element orders.");
        const auto& cell=c.elements.at(index).cell;
        std::array<Bary,10> refs{};
        for (int i=0;i<f.corners;++i) {
            const auto vertex=f.vertices.at(detail.cell.nodes[i]);
            auto ends=identity?EdgeKey{vertex,vertex}:r.parents.at(vertex);
            for (auto original:ends) {
                int k=0;
                while (k<c.corners && c.vertices.at(cell.nodes[k])!=original) ++k;
                require(k<c.corners,"Refinement vertex has no matching ancestor.");
                refs[i][k]+=.5;
            }
        }
        covered[index]+=fraction(f.corners,refs);
        int n=0;
        for (int i=0;i<f.corners;++i) for (int j=i+1;j<f.corners;++j,++n) {
            const int slot=child.edgeSlots[n];
            Bary middle{};
            for (int k=0;k<f.corners;++k) middle[k]=std::midpoint(refs[i][k],refs[j][k]);
            if (slot>=0) refs.at(slot)=middle;
            else {
                // A constrained child edge must have linear traces for
                // every active parent bubble 4*lambda_a*lambda_b.
                int edge=0;
                for (int a=0;a<c.corners;++a) for (int b=a+1;b<c.corners;++b,++edge)
                    require(ancestor.edgeSlots[edge]<0 || refs[i][a]==refs[j][a] || refs[i][b]==refs[j][b],
                            "Child trace cannot represent a quadratic parent edge.");
                if (ancestor.geometry.order==2 || child.geometry.order==2)
                    checkPoint(ancestor.geometry,mapGeometry(ancestor.geometry,middle).point,
                               child.geometry.nodes[f.corners+n]);
            }
        }
        for (int i=0;i<child.count;++i) {
            const auto id=child.nodes.at(i);
            auto& out=result.at(id);
            if (std::isfinite(out)) continue;
            const auto q=evaluateSpace(ancestor,refs[i]);
            double value=0;
            for (int k=0;k<ancestor.count;++k) {
                require(ancestor.nodes.at(k)<values.size(),"Malformed parent connectivity.");
                value+=q.values[k]*values[ancestor.nodes[k]];
            }
            checkPoint(ancestor.geometry,q.point,fine.points[id]);
            require(std::isfinite(value),"Nonfinite finite element transfer.");
            out=value;
        }
    }
    for (double x:covered) require(x==1,"Refinement does not cover the parent support exactly.");
    for (const auto x:result) require(std::isfinite(x),"Transfer found an unused DOF.");
    if (check) check();
    return result;
}
} // namespace penta::mp
