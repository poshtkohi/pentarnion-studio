#include "gaussian_bayes.hpp"
#include "runtime/thread_budget.hpp"

#include <Eigen/Cholesky>
#include <algorithm>
#include <bit>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <numeric>

namespace penta::inference::bayes {
namespace {
using Matrix=Eigen::MatrixXd;
using Vector=Eigen::VectorXd;
using RowMatrix=Eigen::Matrix<double,Eigen::Dynamic,Eigen::Dynamic,Eigen::RowMajor>;
constexpr std::size_t widthLimit=64;

struct Work {
    const GaussianControl& control;
    std::uint64_t done=0;

    void tick(std::size_t amount) {
        if(control.cancelled&&control.cancelled())
            throw Error(ErrorKind::Cancelled,"Gaussian inference cancelled.");
        if(amount>control.maximumWork-done)
            throw Error(ErrorKind::Resource,"Gaussian inference exceeded its native work allowance.");
        done+=amount;
        if(control.charge)control.charge(amount);
    }
};

Matrix matrix(std::span<const double> data,std::size_t rows,std::size_t columns) {
    if(!rows||rows>widthLimit||!columns||columns>widthLimit||data.size()!=rows*columns)
        throw Error(ErrorKind::Input,"Gaussian inference expects well-shaped real matrices of order at most 64.");
    Matrix value=Eigen::Map<const RowMatrix>(data.data(),static_cast<Eigen::Index>(rows),static_cast<Eigen::Index>(columns));
    if(!value.allFinite())throw Error(ErrorKind::Input,"Gaussian inference requires finite data.");
    return value;
}

Matrix symmetric(Matrix value,const char* failure) {
    const auto scale=value.cwiseAbs().maxCoeff();
    const auto defect=(value-value.transpose()).cwiseAbs().maxCoeff();
    if(!std::isfinite(defect)||defect>64*std::numeric_limits<double>::epsilon()*scale)
        throw Error(ErrorKind::Input,failure);
    return .5*value+.5*value.transpose();
}

Eigen::LLT<Matrix> covarianceFactor(const Matrix& value,const char* failure,
                                    ErrorKind kind=ErrorKind::Input) {
    if(!value.allFinite())throw Error(kind,failure);
    Eigen::LLT<Matrix> factor(value);
    if(factor.info()!=Eigen::Success)throw Error(kind,failure);
    return factor;
}

double logDeterminant(const Eigen::LLT<Matrix>& factor) {
    return 2*factor.matrixLLT().diagonal().array().log().sum();
}

std::vector<double> flatten(const Matrix& value) {
    if(!value.allFinite())throw Error(ErrorKind::Arithmetic,"Gaussian inference produced a nonfinite result.");
    const RowMatrix rowMajor=value;
    return {rowMajor.data(),rowMajor.data()+rowMajor.size()};
}

struct Measurement {
    Matrix design, noise;
    Eigen::LLT<Matrix> noiseFactor;
    Measurement(const GaussianObservation& observation,std::size_t state)
        :design(matrix(observation.matrix,observation.rows,state)),
         noise(symmetric(matrix(observation.noise,observation.rows,observation.rows),
                         "The observation covariance must be symmetric.")),
         noiseFactor(covarianceFactor(noise,"The observation covariance must be positive definite.")) {}
};

Matrix informationFactor(const Measurement& measurement,const Eigen::LLT<Matrix>& prior) {
    // Whitening the covariance avoids subtracting nearly equal log determinants.
    Matrix scaled=measurement.design*prior.matrixL();
    measurement.noiseFactor.matrixL().solveInPlace(scaled);
    return Matrix::Identity(scaled.rows(),scaled.rows())+scaled*scaled.transpose();
}

double information(const Measurement& measurement,const Eigen::LLT<Matrix>& prior) {
    const Matrix scaled=informationFactor(measurement,prior);
    const auto factor=covarianceFactor(scaled,"Gaussian information gain is not numerically resolved.",ErrorKind::Arithmetic);
    const auto value=.5*logDeterminant(factor);
    if(!std::isfinite(value)||value < -128*std::numeric_limits<double>::epsilon()*scaled.rows())
        throw Error(ErrorKind::Arithmetic,"Gaussian information gain is not numerically resolved.");
    return std::max(0.0,value);
}

std::size_t workBound(std::size_t state,std::size_t observation,std::size_t prediction=0) {
    const auto total=state+observation+prediction;
    return 12*total*total*total;
}

constexpr std::size_t shapleyDimensionLimit=12;

double shapleyTolerance(std::size_t dimension) {
    return 1024*std::numeric_limits<double>::epsilon()*static_cast<double>(dimension);
}

void summarizeShapley(std::span<const double> values,std::size_t dimension,Work& work,GaussianShapleyResult& result) {
    const auto all=values.size()-1;
    const auto tolerance=shapleyTolerance(dimension);
    // For a subset of size k, the probability weight is 1/(d * C(d-1,k)).
    std::array<long double,shapleyDimensionLimit> weights{};
    weights[0]=1/static_cast<long double>(dimension);
    for(std::size_t k=1;k<dimension;++k) weights[k]=weights[k-1]*k/(dimension-k);
    long double efficiency=0;
    for(std::size_t index=0;index<dimension;++index) {
        work.tick(result.subsets);
        const std::size_t bit=std::size_t(1)<<index;
        long double effect=0;
        for(std::size_t mask=0;mask<all;++mask) {
            if(mask&bit)continue;
            const auto gain=values[mask|bit]-values[mask];
            result.monotonicityDefect=std::max(result.monotonicityDefect,-gain);
            effect+=weights[static_cast<std::size_t>(std::popcount(mask))]*std::max(0.,gain);
        }
        result.effects[index]=static_cast<double>(effect);
        result.varianceContributions[index]=static_cast<double>(effect*result.responseVariance);
        if(!std::isfinite(result.varianceContributions[index]))
            throw Error(ErrorKind::Arithmetic,"A Gaussian Shapley contribution exceeded the finite range.");
        efficiency+=effect;
    }
    result.efficiencyResidual=static_cast<double>(efficiency-1);
    if(result.monotonicityDefect>tolerance||std::abs(result.efficiencyResidual)>tolerance)
        throw Error(ErrorKind::Arithmetic,"Gaussian Shapley decomposition is not numerically resolved.");
}

}

#include "hierarchical_hmc.inc"

std::vector<double> gaussianProposalFactor(std::span<const double> covariance,std::size_t dimension) {
    if(dimension<1||dimension>16)
        throw Error(ErrorKind::Input,"Gaussian proposals support 1 to 16 coordinates.");
    const auto input=matrix(covariance,dimension,dimension);
    const auto scale=input.cwiseAbs().maxCoeff();
    if(!(scale>0))throw Error(ErrorKind::Input,"The proposal covariance must be positive definite.");
    const Matrix normalized=symmetric(input.unaryExpr([scale](double entry){return entry/scale;}),
                                      "The proposal covariance must be symmetric.");
    const auto factor=covarianceFactor(normalized,"The proposal covariance must be numerically positive definite.");
    Matrix lower=factor.matrixL();
    const auto defect=(lower*lower.transpose()-normalized).cwiseAbs().maxCoeff();
    if(!std::isfinite(defect)||defect>128*std::numeric_limits<double>::epsilon()*static_cast<double>(dimension))
        throw Error(ErrorKind::Input,"The proposal covariance factorization failed its reconstruction check.");
    lower*=std::sqrt(scale);
    if((lower.diagonal().array()<=0.).any())
        throw Error(ErrorKind::Input,"The proposal covariance has an unresolved Cholesky diagonal.");
    return flatten(lower);
}

GaussianResult gaussianUpdate(const GaussianRequest& request) {
    Work work{request.control};
    const auto n=request.priorMean.size(),m=request.observation.rows,p=request.prediction.rows;
    if(!n||n>widthLimit||!m||m>widthLimit||p>widthLimit||request.observations.size()!=m)
        throw Error(ErrorKind::Input,"Gaussian prior and observations require 1 to 64 matching coordinates.");
    work.tick(workBound(n,m,p));
    GaussianResult result;
    runtime::ThreadBudget::instance().withReservation([&]{
        const Matrix prior=symmetric(matrix(request.priorCovariance,n,n),"The prior covariance must be symmetric.");
        const auto priorFactor=covarianceFactor(prior,"The prior covariance must be positive definite.");
        const Measurement measurement(request.observation,n);
        const Vector mean=matrix(request.priorMean,n,1);
        const Vector data=matrix(request.observations,m,1);
        const Matrix cross=prior*measurement.design.transpose();
        const Matrix marginal=measurement.design*cross+measurement.noise;
        const auto factor=covarianceFactor(marginal,"The marginal covariance is not numerically positive definite.",
                                            ErrorKind::Arithmetic);
        const Matrix gain=factor.solve(cross.transpose()).transpose();
        const Vector innovation=data-measurement.design*mean;
        const Vector posteriorMean=mean+gain*innovation;
        const Matrix update=Matrix::Identity(static_cast<Eigen::Index>(n),static_cast<Eigen::Index>(n))-gain*measurement.design;
        // The Joseph form avoids computing the posterior by subtracting two close covariances.
        Matrix posterior=update*prior*update.transpose()+gain*measurement.noise*gain.transpose();
        posterior=(.5*posterior+.5*posterior.transpose()).eval();
        covarianceFactor(posterior,"The posterior covariance is not numerically positive definite.",ErrorKind::Arithmetic);
        result.mean=flatten(posteriorMean);
        result.covariance=flatten(posterior);
        const auto whitened=factor.matrixL().solve(innovation).squaredNorm();
        result.whitenedDataResidual=whitened;
        result.logEvidence=-.5*(static_cast<double>(m)*std::log(2*std::numbers::pi)+logDeterminant(factor)+whitened);
        result.informationGain=information(measurement,priorFactor);
        if(!std::isfinite(result.logEvidence)||!std::isfinite(whitened))
            throw Error(ErrorKind::Arithmetic,"Gaussian inference produced nonfinite evidence.");
        if(!p) {
            result.predictiveMean=flatten(measurement.design*posteriorMean);
            result.predictiveCovariance=flatten(measurement.design*posterior*measurement.design.transpose()+measurement.noise);
        } else {
            const Matrix predict=matrix(request.prediction.matrix,p,n);
            Matrix covariance=predict*posterior*predict.transpose();
            if(!request.prediction.noise.empty()) {
                const Matrix noise=symmetric(matrix(request.prediction.noise,p,p),"The prediction covariance must be symmetric.");
                covarianceFactor(noise,"The prediction covariance must be positive definite.");
                covariance+=noise;
            }
            result.predictiveMean=flatten(predict*posteriorMean);
            result.predictiveCovariance=flatten(covariance);
        }
    });
    work.tick(0);
    result.work=work.done;
    return result;
}

GaussianHierarchyResult gaussianHierarchy(const GaussianHierarchyRequest& request) {
    const auto shared=request.sharedMean.size(),local=request.localDimension;
    const auto groups=request.experiments.size();
    const auto predictionRows=request.prediction.rows;
    if(!shared||shared>widthLimit||!local||local>widthLimit||!groups||groups>32||
       predictionRows>widthLimit||
       (!predictionRows&&(!request.prediction.sharedDesign.empty()||!request.prediction.localDesign.empty()||
                          !request.prediction.noise.empty())))
        throw Error(ErrorKind::Input,"Specify 1 to 32 Gaussian experiments and matching shared and local dimensions.");
    const auto trained=shared+groups*local;
    const auto dimension=trained+(predictionRows?local:0);
    if(dimension>widthLimit)
        throw Error(ErrorKind::Input,"The shared and local coordinates, including the optional new experiment, exceed 64.");

    std::size_t rows=0;
    GaussianHierarchyResult result;
    result.experimentOffsets.reserve(groups+1);
    for(const auto& experiment:request.experiments) {
        const auto count=experiment.design.rows;
        if(!count||count>widthLimit-rows||experiment.observations.size()!=count)
            throw Error(ErrorKind::Input,"Gaussian experiments require 1 to 64 total rows with matching data.");
        result.experimentOffsets.push_back(rows+1);
        rows+=count;
    }
    result.experimentOffsets.push_back(rows+1);

    Work work{request.control};
    work.tick(4*(dimension*dimension+rows*(rows+dimension)+predictionRows*dimension));
    Matrix prior=Matrix::Zero(dimension,dimension),design=Matrix::Zero(rows,dimension),noise=Matrix::Zero(rows,rows);
    prior.topLeftCorner(shared,shared)=matrix(request.sharedCovariance,shared,shared);
    const Matrix localCovariance=matrix(request.localCovariance,local,local);
    for(auto column=shared;column<dimension;column+=local)
        prior.block(column,column,local,local)=localCovariance;

    std::vector<double> priorMean(dimension,0),observations;
    std::ranges::copy(request.sharedMean,priorMean.begin());
    observations.reserve(rows);
    for(std::size_t group=0;group<groups;++group) {
        work.tick(0);
        const auto& experiment=request.experiments[group];
        const auto first=result.experimentOffsets[group]-1,count=experiment.design.rows;
        design.block(first,0,count,shared)=matrix(experiment.design.sharedDesign,count,shared);
        design.block(first,shared+group*local,count,local)=matrix(experiment.design.localDesign,count,local);
        noise.block(first,first,count,count)=matrix(experiment.design.noise,count,count);
        observations.insert(observations.end(),experiment.observations.begin(),experiment.observations.end());
    }
    std::vector<double> prediction;
    if(predictionRows) {
        Matrix next=Matrix::Zero(predictionRows,dimension);
        next.leftCols(shared)=matrix(request.prediction.sharedDesign,predictionRows,shared);
        // This block is unobserved, so its covariance retains the local prior uncertainty.
        next.rightCols(local)=matrix(request.prediction.localDesign,predictionRows,local);
        prediction=flatten(next);
    }
    const auto priorValues=flatten(prior),designValues=flatten(design),noiseValues=flatten(noise);
    auto updateControl=request.control;
    updateControl.maximumWork-=work.done;
    result.posterior=gaussianUpdate({priorMean,priorValues,observations,{designValues,noiseValues,rows},
        {prediction,request.prediction.noise,predictionRows},updateControl});
    work.done+=result.posterior.work;
    work.tick(0);
    const Matrix covariance=matrix(result.posterior.covariance,dimension,dimension);
    result.sharedCovariance=flatten(covariance.topLeftCorner(shared,shared));
    result.posterior.covariance=flatten(covariance.topLeftCorner(trained,trained));
    result.posterior.mean.resize(trained);
    result.posterior.work=work.done;
    return result;
}

DesignResult gaussianDesign(std::span<const double> covariance,std::size_t dimension,
    std::span<const GaussianObservation> designs,const GaussianControl& control) {
    if(!dimension||dimension>widthLimit||designs.empty()||designs.size()>64)
        throw Error(ErrorKind::Input,"Gaussian design requires 1 to 64 parameters and candidate designs.");
    Work work{control};
    work.tick(workBound(dimension,0));
    DesignResult result;
    runtime::ThreadBudget::instance().withReservation([&]{
        const Matrix prior=symmetric(matrix(covariance,dimension,dimension),"The prior covariance must be symmetric.");
        const auto priorFactor=covarianceFactor(prior,"The prior covariance must be positive definite.");
        for(const auto& design:designs) {
            if(!design.rows||design.rows>widthLimit)
                throw Error(ErrorKind::Input,"Gaussian designs require 1 to 64 observation rows.");
            work.tick(workBound(dimension,design.rows));
            result.information.push_back(information(Measurement(design,dimension),priorFactor));
        }
    });
    work.tick(0);
    result.bestIndex=1+static_cast<std::size_t>(std::max_element(result.information.begin(),result.information.end())-result.information.begin());
    result.work=work.done;
    return result;
}

GaussianScheduleResult gaussianSchedule(std::span<const double> covariance,std::size_t dimension,
    const GaussianObservation& pool,std::size_t selectedCount,const GaussianControl& control) {
    if(!dimension||dimension>widthLimit||!pool.rows||pool.rows>widthLimit||
       !selectedCount||selectedCount>pool.rows)
        throw Error(ErrorKind::Input,"Gaussian schedules need 1 to 64 candidate rows and a valid selection count.");
    constexpr std::size_t combinationLimit=4096;
    const auto choose=std::min(selectedCount,pool.rows-selectedCount);
    std::size_t combinations=1;
    for(std::size_t i=1;i<=choose;++i) {
        combinations=combinations*(pool.rows-choose+i)/i;
        if(combinations>combinationLimit)
            throw Error(ErrorKind::Resource,"The Gaussian schedule search exceeds 4096 possible selections.");
    }

    Work work{control};
    work.tick(workBound(dimension,pool.rows));
    GaussianScheduleResult result;
    runtime::ThreadBudget::instance().withReservation([&]{
        const Matrix prior=symmetric(matrix(covariance,dimension,dimension),"The prior covariance must be symmetric.");
        const auto priorFactor=covarianceFactor(prior,"The prior covariance must be positive definite.");
        const Measurement full(pool,dimension);
        std::vector<std::size_t> selection(selectedCount);
        std::iota(selection.begin(),selection.end(),0);
        std::vector<double> design(selectedCount*dimension),noise(selectedCount*selectedCount);
        for(;;) {
            work.tick(workBound(dimension,selectedCount));
            for(std::size_t i=0;i<selectedCount;++i) {
                const auto row=static_cast<Eigen::Index>(selection[i]);
                for(std::size_t j=0;j<dimension;++j)
                    design[i*dimension+j]=full.design(row,static_cast<Eigen::Index>(j));
                for(std::size_t j=0;j<selectedCount;++j)
                    noise[i*selectedCount+j]=full.noise(row,static_cast<Eigen::Index>(selection[j]));
            }
            const auto score=information(Measurement({design,noise,selectedCount},dimension),priorFactor);
            if(result.indices.empty()||score>result.information) {
                result.runnerUpInformation=result.information;
                result.information=score;
                result.indices=selection;
            } else {
                result.runnerUpInformation=std::max(result.runnerUpInformation,score);
            }
            ++result.schedulesChecked;

            auto pivot=selectedCount;
            while(pivot>0&&selection[pivot-1]==pool.rows-selectedCount+pivot-1)--pivot;
            if(!pivot)break;
            ++selection[pivot-1];
            for(std::size_t i=pivot;i<selectedCount;++i)selection[i]=selection[i-1]+1;
        }
    });
    work.tick(0);
    if(result.schedulesChecked!=combinations)
        throw Error(ErrorKind::Arithmetic,"The Gaussian schedule enumeration did not cover its finite design set.");
    for(auto& index:result.indices)++index;
    result.work=work.done;
    return result;
}

GaussianShapleyResult gaussianShapley(std::span<const double> coefficients,
                                     std::span<const double> covariance,const GaussianControl& control) {
    constexpr std::size_t dimensionLimit=12;
    const auto dimension=coefficients.size();
    if(!dimension||dimension>dimensionLimit)
        throw Error(ErrorKind::Input,"Gaussian Shapley effects require between one and twelve inputs.");

    Work work{control};
    work.tick(workBound(dimension,0));
    GaussianShapleyResult result;
    result.subsets=std::size_t(1)<<dimension;
    result.effects.resize(dimension);
    result.varianceContributions.resize(dimension);
    runtime::ThreadBudget::instance().withReservation([&] {
        const Matrix sigma=symmetric(matrix(covariance,dimension,dimension),
                                     "The input covariance must be symmetric.");
        const auto factor=covarianceFactor(sigma,"The input covariance must be positive definite.");
        const Vector beta=matrix(coefficients,dimension,1);
        if(beta.isZero(0))
            throw Error(ErrorKind::Input,"Shapley effects are undefined for a constant response.");
        const Vector whitened=factor.matrixL().transpose()*beta;
        result.responseVariance=whitened.squaredNorm();
        if(!std::isfinite(result.responseVariance)||result.responseVariance<=0)
            throw Error(ErrorKind::Arithmetic,"The response variance is outside the finite numerical range.");
        const Vector normalizedCovariance=sigma*beta/std::sqrt(result.responseVariance);
        if(!normalizedCovariance.allFinite())
            throw Error(ErrorKind::Arithmetic,"Covariance with the Gaussian response exceeded the finite range.");

        // v(S) is the explained fraction of response variance when X_S is known.
        // Normalization before squaring keeps moderate covariance rescalings well behaved.
        const auto all=result.subsets-1;
        std::vector<double> values(result.subsets,0);
        values[all]=1;
        const auto tolerance=shapleyTolerance(dimension);
        for(std::size_t mask=1;mask<all;++mask) {
            const auto size=static_cast<std::size_t>(std::popcount(mask));
            work.tick(workBound(size,0)+dimension);
            std::array<Eigen::Index,dimensionLimit> indices{};
            std::size_t selected=0;
            for(std::size_t index=0;index<dimension;++index)
                if(mask&(std::size_t(1)<<index)) indices[selected++]=static_cast<Eigen::Index>(index);
            const auto width=static_cast<Eigen::Index>(size);
            Matrix submatrix(width,width);
            Vector cross(width);
            for(std::size_t i=0;i<size;++i) {
                const auto row=static_cast<Eigen::Index>(i);
                cross(row)=normalizedCovariance(indices[i]);
                for(std::size_t j=0;j<size;++j)
                    submatrix(row,static_cast<Eigen::Index>(j))=sigma(indices[i],indices[j]);
            }
            const auto subFactor=covarianceFactor(submatrix,"A covariance subproblem lost numerical positive definiteness.",
                                                  ErrorKind::Arithmetic);
            values[mask]=subFactor.matrixL().solve(cross).squaredNorm();
            if(!std::isfinite(values[mask])||values[mask]>1+tolerance)
                throw Error(ErrorKind::Arithmetic,"A conditional variance is outside its numerical range.");
        }

        summarizeShapley(values,dimension,work,result);
    });
    work.tick(0);
    result.work=work.done;
    return result;
}

GaussianShapleyResult gaussianShapleyQuadratic(std::span<const double> mean,std::span<const double> covariance,
    std::span<const double> linear,std::span<const double> quadratic,const GaussianControl& control) {
    constexpr std::size_t limit=10;
    const auto dimension=mean.size();
    if(!dimension||dimension>limit)
        throw Error(ErrorKind::Input,"Quadratic Gaussian Shapley effects require 1 to 10 inputs.");
    Work work{control};
    work.tick(workBound(dimension,0));
    GaussianShapleyResult result;
    result.subsets=std::size_t(1)<<dimension;
    result.effects.resize(dimension);
    result.varianceContributions.resize(dimension);
    runtime::ThreadBudget::instance().withReservation([&] {
        const Vector mu=matrix(mean,dimension,1),beta=matrix(linear,dimension,1);
        const Matrix sigma=symmetric(matrix(covariance,dimension,dimension),"The input covariance must be symmetric.");
        const Matrix A=symmetric(matrix(quadratic,dimension,dimension),"The quadratic response matrix must be symmetric.");
        const auto factor=covarianceFactor(sigma,"The input covariance must be positive definite.");
        if(beta.isZero(0)&&A.isZero(0))
            throw Error(ErrorKind::Input,"Shapley effects are undefined for a constant response.");

        // X = mu + L Z, with independent standard-normal coordinates Z.
        const Matrix L=factor.matrixL();
        const Vector offset=A*mu;
        Vector b=L.transpose()*(beta+offset+offset);
        Matrix B=L.transpose()*A*L;
        if(!b.allFinite()||!B.allFinite())
            throw Error(ErrorKind::Arithmetic,"The whitened quadratic response exceeded the numerical range.");
        const auto responseDeviation=std::hypot(b.stableNorm(),std::sqrt(2.)*B.stableNorm());
        result.responseVariance=responseDeviation*responseDeviation;
        if(!std::isfinite(result.responseVariance)||result.responseVariance<=0)
            throw Error(ErrorKind::Arithmetic,"The response variance is outside the finite numerical range.");
        b.array()/=responseDeviation;
        B.array()/=responseDeviation;

        const auto all=result.subsets-1;
        std::vector<double> values(result.subsets,0);
        values[all]=1;
        const auto tolerance=shapleyTolerance(dimension);
        for(std::size_t mask=1;mask<all;++mask) {
            const auto size=static_cast<std::size_t>(std::popcount(mask));
            work.tick(workBound(dimension,size));
            std::array<Eigen::Index,limit> indices{};
            std::size_t selected=0;
            for(std::size_t index=0;index<dimension;++index)
                if(mask&(std::size_t(1)<<index))indices[selected++]=static_cast<Eigen::Index>(index);
            Matrix submatrix(size,size),rows(size,dimension);
            for(std::size_t i=0;i<size;++i) {
                rows.row(i)=L.row(indices[i]);
                for(std::size_t j=0;j<size;++j)submatrix(i,j)=sigma(indices[i],indices[j]);
            }
            const auto subFactor=covarianceFactor(submatrix,"A covariance subproblem lost numerical positive definiteness.",
                                                  ErrorKind::Arithmetic);
            // R maps Z to standard normal observed coordinates. Conditional means
            // of Z are their orthogonal projection R^T R Z.
            subFactor.matrixL().solveInPlace(rows);
            values[mask]=(rows*b).squaredNorm()+2*(rows*B*rows.transpose()).squaredNorm();
            if(!std::isfinite(values[mask])||values[mask]>1+tolerance)
                throw Error(ErrorKind::Arithmetic,"A quadratic conditional variance is outside its numerical range.");
        }
        summarizeShapley(values,dimension,work,result);
    });
    work.tick(0);
    result.work=work.done;
    return result;
}

} // namespace penta::inference::bayes