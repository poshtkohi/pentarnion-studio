#include "runtime/galerkin_reduction.hpp"
#include "runtime/thread_budget.hpp"

#include <Eigen/Cholesky>
#include <Eigen/QR>
#include <algorithm>
#include <cmath>
#include <limits>

namespace penta::reduction {
namespace {
using Matrix=Eigen::MatrixXd;
using Vector=Eigen::VectorXd;
using RowMatrix=Eigen::Matrix<double,Eigen::Dynamic,Eigen::Dynamic,Eigen::RowMajor>;

Matrix matrix(std::span<const double> data,std::size_t rows,std::size_t columns) {
    if(data.size()!=rows*columns)throw Error(ErrorKind::Input,"A Galerkin input has incompatible dimensions.");
    const Matrix value=Eigen::Map<const RowMatrix>(data.data(),rows,columns);
    if(!value.allFinite())throw Error(ErrorKind::Input,"Galerkin inputs must be finite real coordinates.");
    return value;
}

Vector column(std::span<const double> data,std::size_t n,double fallback=0) {
    if(data.empty())return Vector::Constant(n,fallback);
    return matrix(data,n,1);
}

std::vector<double> flatten(const Matrix& value) {
    if(!value.allFinite())throw Error(ErrorKind::Arithmetic,"The reduced model exceeded the finite numerical range.");
    const RowMatrix rowMajor=value;
    return {rowMajor.data(),rowMajor.data()+rowMajor.size()};
}

double relative(const Matrix& error,double scale) {
    const auto value=error.stableNorm()/std::max(scale,std::numeric_limits<double>::min());
    if(!std::isfinite(scale)||!std::isfinite(value))
        throw Error(ErrorKind::Arithmetic,"A Galerkin residual exceeded the finite numerical range.");
    return value;
}

double constraintError(const Matrix& g,const Vector& target,const Vector& anchor,
    const Matrix& v,const Matrix& A,const Matrix& B,const Vector& forcing,double tolerance) {
    // QR provides an orthonormal basis for the entire tangent nullspace.
    Eigen::ColPivHouseholderQR<Matrix> factor(g.transpose());
    factor.setThreshold(tolerance);
    if(factor.rank()!=g.rows())
        throw Error(ErrorKind::Input,"The constraint rows must be numerically independent.");
    const Matrix Q=factor.householderQ()*Matrix::Identity(g.cols(),g.cols());
    const Matrix tangent=Q.rightCols(g.cols()-g.rows());
    double worst=0;
    const auto observe=[&](const Matrix& columns) {
        for(Eigen::Index i=0;i<columns.cols();++i)
            worst=std::max(worst,relative(g*columns.col(i),columns.col(i).stableNorm()));
    };
    observe(v);
    observe(B);
    observe(forcing);
    const Matrix normalAction=g*A;
    const double roundoffAllowance=8*g.cols()*std::numeric_limits<double>::epsilon()/tolerance;
    for(Eigen::Index row=0;row<g.rows();++row) {
        const auto difference=g.row(row).dot(anchor)-target(row);
        const auto scale=g.row(row).cwiseAbs().dot(anchor.cwiseAbs())+std::abs(target(row));
        if(!std::isfinite(difference)||!std::isfinite(scale))
            throw Error(ErrorKind::Arithmetic,"The affine constraint check exceeded the finite numerical range.");
        worst=std::max(worst,std::abs(difference)/std::max(scale,std::numeric_limits<double>::min()));
        const auto cancellationScale=(g.row(row).cwiseAbs()*A.cwiseAbs()).stableNorm();
        worst=std::max(worst,relative(normalAction.row(row)*tangent,
            normalAction.row(row).stableNorm()+roundoffAllowance*cancellationScale));
    }
    return worst;
}

} // namespace

GalerkinResult galerkin(const GalerkinRequest& q) {
    const auto n=q.states,m=q.inputs,p=q.outputs,r=q.rank,k=q.constraints;
    constexpr std::size_t limit=32;
    constexpr double symmetryTolerance=64*std::numeric_limits<double>::epsilon();
    if(!n||n>limit||!m||m>limit||!p||p>limit||!r||r>n||k>n-r||
       !std::isfinite(q.tolerance)||q.tolerance<symmetryTolerance||q.tolerance>1e-6||
       (k?q.constraintValues.size()!=k:!q.constraintMatrix.empty()||!q.constraintValues.empty()))
        throw Error(ErrorKind::Input,"Use a compatible Galerkin model of at most order 32, independent constraints, and a bounded positive tolerance.");
    const auto cancel=[&] {
        if(q.cancelled&&q.cancelled())throw Error(ErrorKind::Cancelled,"Galerkin reduction cancelled.");
    };
    cancel();
    const auto work=24*n*n*n+8*n*n*(m+p)+4*n*r*(m+p);
    if(work>q.maximumWork)throw Error(ErrorKind::Resource,"Galerkin reduction exceeds the native work allowance.");
    if(q.charge)q.charge(work);
    cancel();

    GalerkinResult result;
    result.work=work;
    runtime::ThreadBudget::instance().withReservation([&]{
        const Matrix A=matrix(q.A,n,n),B=matrix(q.B,n,m),C=matrix(q.C,p,n),V=matrix(q.basis,n,r);
        const Vector scales=column(q.stateScales,n,1),anchor=column(q.anchor,n),forcing=column(q.forcing,n);
        if((scales.array()<=0).any())throw Error(ErrorKind::Input,"The Galerkin state scales must be positive.");
        const Vector inverse=scales.cwiseInverse();
        const Matrix lift=scales.asDiagonal()*V;
        const Matrix scaledA=inverse.asDiagonal()*A*scales.asDiagonal();
        const Matrix scaledB=inverse.asDiagonal()*B;
        const Vector scaledForce=inverse.asDiagonal()*(A*anchor+forcing);
        if(!scaledA.allFinite()||!scaledB.allFinite()||!scaledForce.allFinite()||!lift.allFinite()||!inverse.allFinite())
            throw Error(ErrorKind::Arithmetic,"The physical state scaling exceeded the finite numerical range.");

        if(k) {
            Matrix G=matrix(q.constraintMatrix,k,n)*scales.asDiagonal();
            Vector targets=matrix(q.constraintValues,k,1);
            for(std::size_t row=0;row<k;++row) {
                const auto size=G.row(row).stableNorm();
                if(!(size>0)||!std::isfinite(size))
                    throw Error(ErrorKind::Input,"The scaled constraint rows must have finite nonzero norms.");
                G.row(row)/=size;
                targets(row)/=size;
            }
            const Vector scaledAnchor=inverse.asDiagonal()*anchor;
            result.constraintError=constraintError(G,targets,scaledAnchor,V,scaledA,scaledB,scaledForce,q.tolerance);
            if(result.constraintError>q.tolerance)
                throw Error(ErrorKind::Input,"The anchor, basis, generator, forcing or inputs violate the supplied affine constraints.");
        }
        cancel();
        Matrix M=q.metric.empty()?Matrix::Identity(n,n).eval():matrix(q.metric,n,n);
        if((M-M.transpose()).cwiseAbs().maxCoeff()>symmetryTolerance*M.cwiseAbs().maxCoeff())
            throw Error(ErrorKind::Input,"The Galerkin metric must be symmetric.");
        M=(.5*M+.5*M.transpose()).eval();
        const Eigen::LLT<Matrix> factor(M);
        if(factor.info()!=Eigen::Success)
            throw Error(ErrorKind::Input,"The Galerkin metric must be positive definite.");
        const Matrix weight=factor.matrixU();
        const Matrix weightedV=weight*V;
        const Matrix reducedMetric=weightedV.transpose()*weightedV;
        const Eigen::LLT<Matrix> reducedFactor(reducedMetric);
        if(reducedFactor.info()!=Eigen::Success)
            throw Error(ErrorKind::Input,"The Galerkin basis is dependent in the supplied metric.");
        result.metricRcond=reducedFactor.rcond();
        if(!std::isfinite(result.metricRcond)||result.metricRcond<q.tolerance)
            throw Error(ErrorKind::Input,"The reduced metric is too ill-conditioned for the requested tolerance.");
        const Matrix dualNumerator=weightedV.transpose()*weight;
        const Matrix dual=reducedFactor.solve(dualNumerator);
        const Matrix stateImage=scaledA*V;
        const Matrix ar=dual*stateImage,br=dual*scaledB;
        const Vector fr=dual*scaledForce;
        if(!dual.allFinite()||!ar.allFinite()||!br.allFinite()||!fr.allFinite())
            throw Error(ErrorKind::Arithmetic,"The weighted projection exceeded the finite numerical range.");
        result.projectionError=relative(dual*V-Matrix::Identity(r,r),std::sqrt(static_cast<double>(r)));
        const Matrix generatorImage=weight*stateImage;
        const Matrix fullRestricted=weightedV.transpose()*generatorImage,reduced=reducedMetric*ar;
        result.energyError=relative(fullRestricted+fullRestricted.transpose()-reduced-reduced.transpose(),
                                    2*(fullRestricted.stableNorm()+reduced.stableNorm()));
        if(result.projectionError>q.tolerance||result.energyError>q.tolerance)
            throw Error(ErrorKind::Arithmetic,"The weighted lift failed an independent projection or energy-identity check.");

        const Matrix inputImage=weight*scaledB;
        const Vector forceImage=weight*scaledForce;
        result.generatorResidual=relative(generatorImage-weightedV*ar,generatorImage.stableNorm());
        result.inputResidual=relative(inputImage-weightedV*br,inputImage.stableNorm());
        result.forcingResidual=relative(forceImage-weightedV*fr,forceImage.stableNorm());
        result.closedSubspace=std::max({result.generatorResidual,result.inputResidual,result.forcingResidual})<=q.tolerance;
        result.A=flatten(ar);
        result.B=flatten(br);
        result.C=flatten(C*lift);
        result.metric=flatten(reducedMetric);
        result.lift=flatten(lift);
        result.project=flatten(dual*inverse.asDiagonal());
        result.anchor=flatten(anchor);
        result.forcing=flatten(fr);
        result.outputOffset=flatten(C*anchor);
        result.stateScales=flatten(scales);
    });
    cancel();
    return result;
}

} // namespace penta::reduction
