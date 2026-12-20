#include "constitutive_detail.hpp"
#include <Eigen/Cholesky>
#include <Eigen/Eigenvalues>
#include <cmath>
#include <stdexcept>

namespace penta::mp {
double determinant3(const Tensor& a) {
    return a[0]*(a[4]*a[8]-a[5]*a[7])+a[1]*(a[5]*a[6]-a[3]*a[8])+a[2]*(a[3]*a[7]-a[4]*a[6]);
}
Tensor transpose3(const Tensor& a) {
    return {a[0],a[3],a[6],a[1],a[4],a[7],a[2],a[5],a[8]};
}
Tensor multiply3(const Tensor& a,const Tensor& b) {
    Tensor result{};
    for (int i=0;i<3;++i) for (int j=0;j<3;++j)
        for (int k=0;k<3;++k) result[3*i+j]+=a[3*i+k]*b[3*k+j];
    return result;
}
namespace mechanics {
void principalSystem(const Tensor& a,Point& values,Tensor& directions) {
    using Matrix=Eigen::Matrix<double,3,3,Eigen::RowMajor>;
    const Eigen::Map<const Matrix> input(a.data());
    if (!input.allFinite() || !input.isApprox(input.transpose(),1e-10))
        throw std::invalid_argument("Principal values require a finite symmetric tensor.");
    Eigen::SelfAdjointEigenSolver<Eigen::Matrix3d> eig((input+input.transpose())*0.5);
    if (eig.info()!=Eigen::Success || !eig.eigenvalues().allFinite())
        throw std::domain_error("Principal value decomposition failed.");
    for (int i=0;i<3;++i) {
        values[i]=eig.eigenvalues()[2-i];
        for (int j=0;j<3;++j) directions[3*j+i]=eig.eigenvectors()(j,2-i);
    }
}
Stiffness stiffness(const ElasticMaterial& m,double shear,double bulk,bool mixed) {
    Stiffness result{};
    using Matrix=Eigen::Matrix<double,6,6,Eigen::RowMajor>;
    Eigen::Map<Matrix> C(result.data());
    const auto& a=m.constants;
    if (m.model=="orthotropic") {
        if (a.size()!=9) throw std::invalid_argument("Expected E1,E2,E3,nu12,nu23,nu13,G12,G23,G13.");
        Matrix S=Matrix::Zero();
        for (int i=0;i<3;++i) {
            if (!(a[i]>0 && a[6+i]>0)) throw std::invalid_argument("Orthotropic moduli must be positive.");
            S(i,i)=1/a[i];
            S(3+i,3+i)=1/a[6+i];
        }
        S(0,1)=S(1,0)=-a[3]/a[0];
        S(1,2)=S(2,1)=-a[4]/a[1];
        S(0,2)=S(2,0)=-a[5]/a[0];
        Eigen::LLT<Matrix> factor(S);
        if (!S.allFinite() || factor.info()!=Eigen::Success)
            throw std::invalid_argument("Orthotropic compliance must be positive definite.");
        C=factor.solve(Matrix::Identity());
    } else if (m.model=="anisotropic") {
        if (a.size()!=36) throw std::invalid_argument("Expected a symmetric 6 by 6 stiffness.");
        C=Eigen::Map<const Matrix>(a.data());
        if (!C.isApprox(C.transpose(),1e-12) || C.llt().info()!=Eigen::Success)
            throw std::invalid_argument("Anisotropic stiffness must be symmetric positive definite.");
        C=(0.5*(C+C.transpose())).eval();
    } else {
        C.topLeftCorner<3,3>().setConstant((mixed ? 0 : bulk)-2*shear/3);
        for (int i=0;i<3;++i) {
            C(i,i)+=2*shear;
            C(i+3,i+3)=shear;
        }
    }
    if (!C.allFinite()) throw std::invalid_argument("Nonfinite stiffness.");
    return result;
}
} // namespace mechanics
} // namespace penta::mp
