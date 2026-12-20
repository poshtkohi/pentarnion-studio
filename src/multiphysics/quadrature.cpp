#include "penta/quadrature.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace penta::mp {
namespace {
using Rule=std::vector<QuadraturePoint>;
struct Pair {double node,weight;};

// Golub-Welsch Jacobi matrix for (1-x)^alpha on [0,1]. Orthonormal
// recurrence gives the normalised weights from the first eigenvector row.
// Only 1 to 7 nodes are needed, so small Jacobi rotations suffice.
std::vector<Pair> jacobi(int n,double alpha) {
    double a[7][7]{},first[7]={1.};
    for (int i=0;i<n;++i) {
        double m=2*i+alpha;
        a[i][i]=(m?1.-alpha*alpha/(m*(m+2)):1.)/2;
        if (i) a[i][i-1]=a[i-1][i]=i*(i+alpha)/(m*std::sqrt(m*m-1));
    }
    for (int iter=0;iter<1024;++iter) {
        int i=0,j=0;
        double peak=0;
        for (int l=0;l<n;++l) for (int k=l+1;k<n;++k) if (std::abs(a[l][k])>peak) {
            i=l; j=k; peak=std::abs(a[l][k]);
        }
        if (peak<1e-17) break;
        const double r=(a[j][j]-a[i][i])/(2*a[i][j]);
        const double t=std::copysign(1.,r)/(std::abs(r)+std::hypot(1.,r));
        const double c=1/std::sqrt(1+t*t),s=t*c;
        auto rotate=[&](double& x,double& y) {
            const auto tmp=c*x-s*y; y=s*x+c*y; x=tmp;
        };
        rotate(first[i],first[j]);
        for (int k=0;k<n;++k) if (k!=i && k!=j) {
            rotate(a[k][i],a[k][j]);
            a[i][k]=a[k][i]; a[j][k]=a[k][j];
        }
        a[i][i]-=t*a[i][j]; a[j][j]+=t*a[i][j]; a[i][j]=a[j][i]=0;
    }
    std::vector<Pair> out;
    for (int i=0;i<n;++i) out.push_back({a[i][i],first[i]*first[i]});
    return out;
}

Rule makeRule(int dim,int degree) {
    if (degree==1) {
        QuadraturePoint q;
        q.weight=1;
        std::fill_n(q.bary.begin(),dim+1,1./(dim+1));
        return {q};
    }
    Rule result;
    // Permutation orbits give positive, symmetric, economical degree 5
    // rules for affine triangles and tetrahedra, including P2 mass terms.
    auto orbit=[&](Bary point,double w) {
        for (int i=0;i<dim;++i) for (int j=i+1;j<=dim;++j)
            if (point[i]>point[j]) std::swap(point[i],point[j]);
        do {result.push_back({point,w});}
        while (std::next_permutation(point.begin(),point.begin()+dim+1));
    };
    if (dim==2 && degree>=3 && degree<=5) {
        orbit({1./3,1./3,1./3},.225);
        for (double s:{-std::sqrt(15.),std::sqrt(15.)}) {
            const double b=(6+s)/21;
            orbit({1-2*b,b,b},(155+s)/1200);
        }
        return result;
    }
    if (dim==3 && degree>=3 && degree<=5) {
        const double x=.0927352503108912264, y=.3108859192633006102, z=.0455037041256496495;
        orbit({x,x,x,1-3*x},.0734930431163619495);
        orbit({y,y,y,1-3*y},.1126879257180158508);
        orbit({z,z,.5-z,.5-z},.0425460207770814664);
        return result;
    }
    // Collapsed tensor product. Account for the Duffy determinant in the
    // Jacobi weights, not the shape functions or the physical Jacobian.
    const int n=degree/2+1;
    std::array<std::vector<Pair>,3> rules;
    for (int k=0;k<dim;++k) rules[k]=jacobi(n,dim-1-k);
    auto expand=[&](auto self,int axis,Bary b,double rest,double weight)->void {
        if (axis==dim) {b[0]=rest; result.push_back({b,weight}); return;}
        for (const auto& v:rules[axis]) {
            b[axis+1]=rest*v.node;
            self(self,axis+1,b,rest*(1-v.node),weight*v.weight);
        }
    };
    expand(expand,0,{},1,1);
    return result;
}
} // namespace

const std::vector<QuadraturePoint>& quadrature(int dim,int degree) {
    if (dim<1 || dim>3 || degree<1 || degree>12)
        throw std::invalid_argument("Use simplex dimension 1..3 and quadrature degree 1..12.");
    static const auto rules=[] {
        std::array<std::array<Rule,12>,3> result;
        for (int d=1;d<=3;++d) for (int n=1;n<=12;++n) result[d-1][n-1]=makeRule(d,n);
        return result;
    }();
    return rules[dim-1][degree-1];
}
} // namespace penta::mp
