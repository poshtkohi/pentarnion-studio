#include "penta/basis.hpp"
#include <stdexcept>
namespace penta::mp {
Basis lagrange(int dim,int order,const Bary& b,const std::array<Point,4>& g) {
    if (dim<1 || dim>3 || (order!=1 && order!=2))
        throw std::invalid_argument("Use order 1 or 2 on a segment, triangle or tetrahedron.");
    Basis result;
    for (int i=0;i<=dim;++i) {
        result.values[i]=order==1?b[i]:b[i]*(2*b[i]-1);
        for (int k=0;k<3;++k) result.gradients[i][k]=(order==1?1:4*b[i]-1)*g[i][k];
    }
    if (order==2) {
        int edge=dim+1;
        for (int i=0;i<=dim;++i) for (int j=i+1;j<=dim;++j,++edge) {
            result.values[edge]=4*b[i]*b[j];
            for (int k=0;k<3;++k) result.gradients[edge][k]=4*(b[i]*g[j][k]+b[j]*g[i][k]);
        }
    }
    return result;
}
} // namespace penta::mp
