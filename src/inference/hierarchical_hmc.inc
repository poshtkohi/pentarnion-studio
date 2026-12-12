// Scores for a noncentred normal model with inferred group and observation scales.
namespace {
struct HierarchicalScore {
    std::vector<double> observations,priorMean,priorScale;
    std::vector<std::size_t> group;
    Matrix scaleDesign;
    Eigen::LLT<Matrix> factor;
    std::function<void(std::size_t)> charge;
    std::size_t groupCount=0;
    double logConstant=0;

    std::optional<double> operator()(std::span<const double> point,std::span<double> gradient) const {
        const auto rows=observations.size(),noiseColumns=static_cast<std::size_t>(scaleDesign.cols());
        const auto fixed=2+noiseColumns,dimension=fixed+groupCount;
        if(point.size()!=dimension||gradient.size()!=dimension)
            throw Error(ErrorKind::Input,"Hierarchical posterior coordinates do not match the specified groups and scales.");
        if(charge)charge(rows*(rows+noiseColumns+8)+dimension*4);
        const auto tau=std::exp(point[1]);
        if(!(tau>0)||!std::isfinite(tau))return {};
        const Eigen::Map<const Vector> beta(point.data()+2,static_cast<Eigen::Index>(noiseColumns));
        const Vector logScales=scaleDesign*beta;
        const Vector inverseScale=(-logScales.array()).exp().matrix();
        if(!inverseScale.allFinite()||(inverseScale.array()<=0).any())return {};
        Vector residual(static_cast<Eigen::Index>(rows));
        for(std::size_t i=0;i<rows;++i) {
            const auto centre=point[0]+tau*point[fixed+group[i]];
            residual[i]=(observations[i]-centre)*inverseScale[i];
        }
        if(!residual.allFinite())return {};
        const Vector score=factor.solve(residual);
        if(!score.allFinite())return {};
        long double logDensity=logConstant-.5L*static_cast<long double>(residual.dot(score))-logScales.sum();
        for(std::size_t j=0;j<dimension;++j) {
            const auto displacement=j<fixed?point[j]-priorMean[j]:point[j];
            const auto sigma=j<fixed?priorScale[j]:1.;
            const auto normalized=displacement/sigma;
            logDensity-=.5L*normalized*normalized;
            gradient[j]=-normalized/sigma;
        }
        for(std::size_t i=0;i<rows;++i) {
            const auto zIndex=fixed+group[i];
            const auto meanScore=score[i]*inverseScale[i];
            gradient[0]+=meanScore;
            gradient[1]+=meanScore*tau*point[zIndex];
            gradient[zIndex]+=meanScore*tau;
            const auto scaleScore=score[i]*residual[i]-1;
            for(std::size_t j=0;j<noiseColumns;++j)gradient[2+j]+=scaleDesign(i,j)*scaleScore;
        }
        if(!std::isfinite(logDensity)||std::abs(logDensity)>std::numeric_limits<double>::max()||
           !std::all_of(gradient.begin(),gradient.end(),[](double x){return std::isfinite(x);}))
            return {};
        return static_cast<double>(logDensity);
    }
};
} // namespace

std::function<std::optional<double>(std::span<const double>,std::span<double>)>
gaussianHierarchicalScore(const GaussianHierarchicalScoreRequest& request) {
    const auto rows=request.observations.size(),fixed=2+request.noiseColumns;
    if(rows<2||rows>widthLimit||request.groups.size()!=rows||request.groupCount<2||
       request.groupCount>rows||!request.noiseColumns||fixed+request.groupCount>16||
       request.priorMean.size()!=fixed||request.priorScale.size()!=fixed)
        throw Error(ErrorKind::Input,"Hierarchical Gaussian HMC requires 2 to 64 observations, at least two groups and at most sixteen coordinates.");
    std::vector<bool> seen(request.groupCount);
    for(const auto group:request.groups) {
        if(group>=request.groupCount)throw Error(ErrorKind::Input,"Hierarchical group labels must be consecutive.");
        seen[group]=true;
    }
    if(!std::all_of(seen.begin(),seen.end(),[](bool present){return present;}))
        throw Error(ErrorKind::Input,"Every hierarchical group must have observations.");
    if(!std::all_of(request.priorMean.begin(),request.priorMean.end(),[](double x){return std::isfinite(x);})||
       !std::all_of(request.priorScale.begin(),request.priorScale.end(),[](double x){return std::isfinite(x)&&x>0;})||
       !std::all_of(request.observations.begin(),request.observations.end(),[](double x){return std::isfinite(x);}))
        throw Error(ErrorKind::Input,"Observations and prior means must be finite and prior scales strictly positive.");
    if(request.charge)request.charge(8*rows*rows*rows);
    auto design=matrix(request.noiseDesign,rows,request.noiseColumns);
    auto correlation=request.correlation.empty()?Matrix(Matrix::Identity(rows,rows)):
        symmetric(matrix(request.correlation,rows,rows),"The residual correlation must be symmetric.");
    for(std::size_t i=0;i<rows;++i)
        if(std::abs(correlation(i,i)-1)>32*std::numeric_limits<double>::epsilon())
            throw Error(ErrorKind::Input,"The residual correlation must have unit diagonal.");
    auto factor=covarianceFactor(correlation,"The residual correlation must be positive definite.");
    const auto rcond=factor.rcond();
    if(!std::isfinite(rcond)||rcond<=64*std::numeric_limits<double>::epsilon()*rows)
        throw Error(ErrorKind::Input,"The residual correlation is not resolved at binary64 precision.");
    const auto dimension=fixed+request.groupCount;
    double constant=-.5*(rows+dimension)*std::log(2*std::numbers::pi)-.5*logDeterminant(factor);
    for(const auto scale:request.priorScale)constant-=std::log(scale);
    return HierarchicalScore{
        {request.observations.begin(),request.observations.end()},
        {request.priorMean.begin(),request.priorMean.end()},
        {request.priorScale.begin(),request.priorScale.end()},
        {request.groups.begin(),request.groups.end()},
        std::move(design),std::move(factor),request.charge,request.groupCount,constant};
}
