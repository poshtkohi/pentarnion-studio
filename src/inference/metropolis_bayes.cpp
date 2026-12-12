#include "metropolis_bayes.hpp"
#include "gaussian_bayes.hpp"
#include "noise_models.hpp"

#include <boost/math/distributions/normal.hpp>
#include <algorithm>
#include <bit>
#include <chrono>
#include <limits>
#include <numeric>

namespace penta::inference::bayes {
namespace {
using Clock=std::chrono::steady_clock;

struct Budget {
    const MetropolisRequest& request;
    std::uint64_t work=0;
    Clock::time_point started=Clock::now();

    void tick(std::size_t amount) {
        if(request.cancelled&&request.cancelled())
            throw Error(ErrorKind::Cancelled,"Metropolis sampling cancelled.");
        if(amount>request.maximumWork-work||
           std::chrono::duration<double>(Clock::now()-started).count()>request.maximumSeconds)
            throw Error(ErrorKind::Resource,"Metropolis sampling reached its work or wall-time limit.");
        work+=amount;
        if(amount&&request.charge)request.charge(amount);
    }
};

bool allFinite(std::span<const double> data) {
    return std::all_of(data.begin(),data.end(),[](double value){return std::isfinite(value);});
}

double finite(long double value) {
    if(!std::isfinite(value)||std::abs(value)>std::numeric_limits<double>::max())
        throw Error(ErrorKind::Arithmetic,"A Metropolis summary is outside finite binary64.");
    return static_cast<double>(value);
}

bool inside(const MetropolisRequest& request,std::span<const double> point) {
    if(!allFinite(point))return false;
    for(std::size_t i=0;i<request.lower.size();++i)
        if(point[i]<request.lower[i]||point[i]>request.upper[i])return false;
    return true;
}

void validate(const MetropolisRequest& r) {
    const auto d=r.dimension;
    const bool hamiltonian=bool(r.logDensityGradient);
    if(d<1||d>16||r.chains<2||r.chains>16||r.draws<16||r.draws>16'384||
       r.chains*r.draws>65'536||r.warmup>100'000||r.thin<1||r.thin>32||
       r.diagnosticsLag<3||r.diagnosticsLag>1023||r.proposalDegrees>64||
       !std::isfinite(r.maximumSeconds)||r.maximumSeconds<=0||r.maximumSeconds>3600||
       (!hamiltonian&&!r.logDensity)||r.starts.size()!=d*r.chains||
       (!hamiltonian&&(r.proposalFactor.empty()==r.proposalCovariance.empty()||
        (r.proposalCovariance.empty()?r.proposalFactor.size():r.proposalCovariance.size())!=d*d))||
       (!r.proposalCenter.empty()&&(r.proposalCenter.size()!=d||r.adapt))||
       r.lower.size()!=r.upper.size()||(!r.lower.empty()&&r.lower.size()!=d)||
       bool(r.predict)!=(r.predictionSize!=0)||r.predictionSize>16||r.predictiveNormals>8||
       (!r.predict&&r.predictiveNormals))
        throw Error(ErrorKind::Input,"Invalid bounded Metropolis dimensions, options or callback configuration.");
    if(hamiltonian&&(r.slice||r.logDensity||r.proposalDegrees||!r.proposalFactor.empty()||
       !r.proposalCovariance.empty()||!r.proposalCenter.empty()||r.hmcMass.size()!=d||
       !allFinite(r.hmcMass)||std::any_of(r.hmcMass.begin(),r.hmcMass.end(),[](double mass){return mass<=0;})||
       r.hmcLeapfrogSteps<1||r.hmcLeapfrogSteps>128||!std::isfinite(r.hmcStepSize)||r.hmcStepSize<=0||
       r.hmcStepSize>1e4||!std::isfinite(r.hmcTargetAcceptance)||r.hmcTargetAcceptance<.5||r.hmcTargetAcceptance>.99))
        throw Error(ErrorKind::Input,"Hamiltonian sampling requires positive diagonal mass, step size, and valid trajectory controls.");
    if(r.slice&&(r.adapt||r.proposalDegrees||!r.proposalCenter.empty()||!r.proposalCovariance.empty()||
                 r.sliceStepsOut<1||r.sliceStepsOut>4096||r.sliceMaximumShrinks<1||r.sliceMaximumShrinks>65536))
        throw Error(ErrorKind::Input,"Slice sampling requires fixed diagonal widths and valid step-out and shrink limits.");
    if(!allFinite(r.starts)||!allFinite(r.proposalFactor)||!allFinite(r.proposalCovariance)||
       !allFinite(r.proposalCenter)||!allFinite(r.lower)||!allFinite(r.upper))
        throw Error(ErrorKind::Input,"Metropolis starts, proposals and support limits must be finite.");
    for(std::size_t i=0;i<d;++i) {
        if(!r.lower.empty()&&r.lower[i]>=r.upper[i])
            throw Error(ErrorKind::Input,"Metropolis support widths must be strictly positive.");
        if(r.proposalFactor.empty())continue;
        if(r.proposalFactor[i*d+i]<=0)
            throw Error(ErrorKind::Input,"Proposal factor diagonals must be strictly positive.");
        if(r.slice)for(std::size_t j=0;j<i;++j)
            if(r.proposalFactor[i*d+j]!=0)throw Error(ErrorKind::Input,"Slice widths must be diagonal.");
        for(std::size_t j=i+1;j<d;++j)
            if(r.proposalFactor[i*d+j]!=0)throw Error(ErrorKind::Input,"The proposal factor must be lower triangular.");
    }
}

std::optional<double> density(const MetropolisRequest& r,MetropolisResult& result,
                              std::span<const double> point) {
    if(!inside(r,point)) {
        ++result.outsideSupport;
        return {};
    }
    ++result.evaluations;
    auto value=r.logDensity(point);
    if(!value)++result.outsideSupport;
    else if(!std::isfinite(*value))
        throw Error(ErrorKind::Arithmetic,"The native log-density must be finite on its declared support.");
    return value;
}

// The fixed Gaussian or Student t normalization cancels in the Hastings ratio.
long double proposalQuadratic(std::span<const double> point,std::span<const double> center,
                             std::span<const double> factor,std::span<long double> whitened,Budget& budget) {
    const auto dimension=point.size();
    budget.tick(dimension*(dimension+2));
    long double result=0;
    for(std::size_t row=0;row<dimension;++row) {
        auto component=static_cast<long double>(point[row])-center[row];
        for(std::size_t column=0;column<row;++column)
            component-=static_cast<long double>(factor[row*dimension+column])*whitened[column];
        whitened[row]=component/factor[row*dimension+row];
        result+=whitened[row]*whitened[row];
    }
    if(!std::isfinite(result))
        throw Error(ErrorKind::Arithmetic,"The independence proposal density is not numerically resolved.");
    return result;
}

void drawSliceChain(const MetropolisRequest& r,MetropolisResult& out,Budget& budget,std::size_t chain) {
    const auto d=r.dimension;
    const auto start=r.starts.subspan(chain*d,d);
    std::vector<double> point(start.begin(),start.end()),trial(point);
    budget.tick(d);
    auto current=density(r,out,point);
    if(!current)throw Error(ErrorKind::Input,"Every slice chain must start inside its target support.");
    std::mt19937_64 rng(noise::mix(r.seed^static_cast<std::uint64_t>(chain)));
    std::mt19937_64 predictiveRng(noise::mix(r.seed^UINT64_C(0x988dbc7a226f0ab5)^static_cast<std::uint64_t>(chain)));
    std::vector<double> predictiveInput(d+r.predictiveNormals);
    const auto uniform=[&] {return std::min(noise::uniform(rng),std::nextafter(1.,0.));};
    const auto above=[&](std::size_t coordinate,long double candidate,long double logSlice) {
        budget.tick(8+d);
        if(!std::isfinite(candidate)||std::abs(candidate)>std::numeric_limits<double>::max())
            throw Error(ErrorKind::Arithmetic,"A slice bracket exceeded finite binary64.");
        trial=point;
        trial[coordinate]=static_cast<double>(candidate);
        const auto value=density(r,out,trial);
        return value&&static_cast<long double>(*value)-static_cast<long double>(*current)>logSlice;
    };
    for(std::size_t sweep=0;sweep<r.warmup+r.draws*r.thin;++sweep) {
        for(std::size_t coordinate=0;coordinate<d;++coordinate) {
            const auto origin=point[coordinate],width=out.proposalFactor[coordinate*d+coordinate];
            const long double logSlice=std::log(uniform());
            long double left=static_cast<long double>(origin)-width*uniform();
            long double right=left+width;
            auto remainingLeft=std::min(r.sliceStepsOut-1,
                static_cast<std::size_t>(uniform()*r.sliceStepsOut));
            auto remainingRight=r.sliceStepsOut-1-remainingLeft;
            while(remainingLeft&&above(coordinate,left,logSlice)) {
                --remainingLeft;
                left-=width;
            }
            while(remainingRight&&above(coordinate,right,logSlice)) {
                --remainingRight;
                right+=width;
            }
            if(!r.lower.empty()) {
                left=std::max(left,static_cast<long double>(r.lower[coordinate]));
                right=std::min(right,static_cast<long double>(r.upper[coordinate]));
            }
            bool accepted=false;
            for(std::size_t shrink=0;shrink<r.sliceMaximumShrinks;++shrink) {
                budget.tick(12+d);
                if(static_cast<double>(left)==static_cast<double>(right))
                    throw Error(ErrorKind::Arithmetic,"A slice bracket collapsed at binary64 precision.");
                const auto candidate=left+uniform()*(right-left);
                if(!std::isfinite(candidate)||std::abs(candidate)>std::numeric_limits<double>::max())
                    throw Error(ErrorKind::Arithmetic,"A slice draw exceeded finite binary64.");
                trial=point;
                trial[coordinate]=static_cast<double>(candidate);
                const auto proposed=density(r,out,trial);
                if(proposed&&static_cast<long double>(*proposed)-static_cast<long double>(*current)>logSlice) {
                    point.swap(trial);
                    current=proposed;
                    accepted=true;
                    break;
                }
                if(candidate<origin)left=candidate;
                else right=candidate;
            }
            if(!accepted)throw Error(ErrorKind::Resource,"The slice shrink limit was reached.");
        }
        if(sweep<r.warmup||(sweep-r.warmup+1)%r.thin)continue;
        out.samples.insert(out.samples.end(),point.begin(),point.end());
        out.logDensity.push_back(*current);
        out.chain.push_back(static_cast<double>(chain+1));
        if(r.predict) {
            budget.tick(r.predictionSize+8*r.predictiveNormals);
            std::copy(point.begin(),point.end(),predictiveInput.begin());
            for(std::size_t k=d;k<predictiveInput.size();++k)
                predictiveInput[k]=noise::normal(predictiveRng);
            const auto first=out.predictiveSamples.size();
            out.predictiveSamples.resize(first+r.predictionSize);
            auto output=std::span<double>(out.predictiveSamples).subspan(first,r.predictionSize);
            r.predict(predictiveInput,output);
            if(!allFinite(output))throw Error(ErrorKind::Arithmetic,"The native prediction returned nonfinite data.");
        }
    }
    out.warmupAcceptance.push_back(r.warmup?1:0);
    out.acceptance.push_back(1);
    out.proposalMultiplier.push_back(1);
}

#include "hamiltonian_bayes.inc"

void drawChain(const MetropolisRequest& r,MetropolisResult& out,Budget& budget,std::size_t chain) {
    const auto d=r.dimension;
    const auto start=r.starts.subspan(chain*d,d);
    std::vector<double> point(start.begin(),start.end()),proposal(d),noiseValues(d);
    budget.tick(d);
    auto current=density(r,out,point);
    if(!current)throw Error(ErrorKind::Input,"Every Metropolis chain must start inside its target support.");
    const bool independence=!r.proposalCenter.empty();
    const auto degrees=r.proposalDegrees;
    const auto logPenalty=[degrees,d](long double quadratic) {
        if(!degrees)return quadratic/2;
        const auto nu=static_cast<long double>(degrees);
        return (nu+static_cast<long double>(d))/2*std::log1p(quadratic/nu);
    };
    std::vector<long double> whitened(independence?d:0);
    const std::span<const double> factor=out.proposalFactor;
    auto currentQuad=independence?proposalQuadratic(point,r.proposalCenter,factor,whitened,budget):0.L;
    std::mt19937_64 rng(noise::mix(r.seed^static_cast<std::uint64_t>(chain)));
    std::mt19937_64 predictiveRng(noise::mix(r.seed^UINT64_C(0x988dbc7a226f0ab5)^static_cast<std::uint64_t>(chain)));
    std::vector<double> predictiveInput(d+r.predictiveNormals);
    double logMultiplier=0;
    const double target=d==1?.44:.234;
    std::size_t acceptedWarmup=0,acceptedRetained=0;
    for(std::size_t i=0;i<r.warmup+r.draws*r.thin;++i) {
        budget.tick(12+d*(d+8));
        auto multiplier=std::exp(logMultiplier);
        for(auto& value:noiseValues)value=noise::normal(rng);
        if(degrees) {
            budget.tick(8*degrees);
            double chiSquare=0;
            for(std::size_t k=0;k<degrees;++k) {
                const double normal=noise::normal(rng);
                chiSquare+=normal*normal;
            }
            if(!(chiSquare>0)||!std::isfinite(chiSquare))
                throw Error(ErrorKind::Arithmetic,"The Student t proposal scale was not resolved.");
            multiplier*=std::sqrt(static_cast<double>(degrees)/chiSquare);
        }
        for(std::size_t row=0;row<d;++row) {
            long double delta=0;
            for(std::size_t k=0;k<=row;++k)
                delta+=static_cast<long double>(factor[row*d+k])*noiseValues[k];
            const auto origin=independence?r.proposalCenter[row]:point[row];
            proposal[row]=static_cast<double>(origin+multiplier*delta);
        }
        const auto proposed=density(r,out,proposal);
        const auto logUniform=std::log(noise::uniform(rng));
        const auto proposedQuad=proposed&&independence?
            proposalQuadratic(proposal,r.proposalCenter,factor,whitened,budget):0.L;
        bool accepted=false;
        if(proposed) {
            auto ratio=static_cast<long double>(*proposed)-*current;
            if(independence) {
                ratio+=degrees?logPenalty(proposedQuad)-logPenalty(currentQuad):(proposedQuad-currentQuad)/2;
                if(!std::isfinite(ratio))
                    throw Error(ErrorKind::Arithmetic,"The independence Hastings ratio is not numerically resolved.");
            }
            accepted=logUniform<std::min(0.L,ratio);
        }
        if(accepted) {
            point.swap(proposal);
            current=proposed;
            currentQuad=proposedQuad;
        }
        if(i<r.warmup) {
            acceptedWarmup+=accepted;
            if(r.adapt) {
                const auto gain=std::min(.15,1/std::sqrt(20+static_cast<double>(i)));
                logMultiplier=std::clamp(logMultiplier+gain*(static_cast<double>(accepted)-target),-8.,8.);
            }
            continue;
        }
        acceptedRetained+=accepted;
        if((i-r.warmup+1)%r.thin)continue;
        out.samples.insert(out.samples.end(),point.begin(),point.end());
        out.logDensity.push_back(*current);
        out.chain.push_back(static_cast<double>(chain+1));
        if(r.predict) {
            budget.tick(r.predictionSize+8*r.predictiveNormals);
            std::copy(point.begin(),point.end(),predictiveInput.begin());
            for(std::size_t k=d;k<predictiveInput.size();++k)
                predictiveInput[k]=noise::normal(predictiveRng);
            const auto first=out.predictiveSamples.size();
            out.predictiveSamples.resize(first+r.predictionSize);
            auto output=std::span<double>(out.predictiveSamples).subspan(first,r.predictionSize);
            r.predict(predictiveInput,output);
            if(!allFinite(output))throw Error(ErrorKind::Arithmetic,"The native prediction returned nonfinite data.");
        }
    }
    out.warmupAcceptance.push_back(r.warmup?static_cast<double>(acceptedWarmup)/static_cast<double>(r.warmup):0);
    out.acceptance.push_back(static_cast<double>(acceptedRetained)/static_cast<double>(r.draws*r.thin));
    out.proposalMultiplier.push_back(std::exp(logMultiplier));
}

void moments(std::span<const double> data,std::size_t width,std::vector<double>& mean,
             std::vector<double>& covariance,Budget& budget) {
    const auto rows=data.size()/width;
    std::vector<long double> mu(width),delta(width),sum(width*width);
    for(std::size_t row=0;row<rows;++row) {
        budget.tick(width*(width+1));
        const auto count=static_cast<long double>(row+1);
        for(std::size_t i=0;i<width;++i) {
            delta[i]=data[row*width+i]-mu[i];
            mu[i]+=delta[i]/count;
        }
        const auto factor=(count-1)/count;
        for(std::size_t i=0;i<width;++i)
            for(std::size_t j=0;j<=i;++j)
                sum[i*width+j]+=factor*delta[i]*delta[j];
    }
    covariance.resize(width*width);
    for(std::size_t i=0;i<width;++i) {
        mean.push_back(finite(mu[i]));
        for(std::size_t j=0;j<=i;++j)
            covariance[i*width+j]=covariance[j*width+i]=finite(sum[i*width+j]/static_cast<long double>(rows-1));
    }
}

double quantile(std::span<const double> sorted,double p) {
    const auto offset=p*static_cast<double>(sorted.size()-1);
    const auto left=static_cast<std::size_t>(offset);
    return std::lerp(sorted[left],sorted[std::min(left+1,sorted.size()-1)],offset-static_cast<double>(left));
}

std::vector<double> ranks(const std::vector<double>& data,Budget& budget) {
    const auto size=data.size();
    budget.tick(size*(8+std::bit_width(size)));
    std::vector<std::size_t> order(size);
    std::iota(order.begin(),order.end(),0);
    std::sort(order.begin(),order.end(),[&](auto a,auto b){return data[a]<data[b];});
    std::vector<double> result(size);
    const boost::math::normal_distribution<double> normal;
    for(std::size_t i=0;i<size;) {
        auto end=i+1;
        while(end<size&&data[order[end]]==data[order[i]])++end;
        const auto rank=(static_cast<double>(i+end)+1)/2;
        const auto value=boost::math::quantile(normal,(rank-.375)/(static_cast<double>(size)+.25));
        for(;i<end;++i)result[order[i]]=value;
    }
    return result;
}

struct SplitStatistics {
    const std::vector<double>& values;
    std::size_t length;
    std::vector<double> means;
    double within=0,variance=0;

    SplitStatistics(const std::vector<double>& samples,std::size_t halfLength)
        :values(samples),length(halfLength),means(values.size()/length) {
        const auto chains=means.size();
        const auto size=static_cast<double>(length);
        for(std::size_t chain=0;chain<chains;++chain) {
            const auto* x=values.data()+chain*length;
            auto& mean=means[chain];
            if(std::all_of(x+1,x+length,[&](double value){return value==x[0];})) {
                mean=x[0];
                continue;
            }
            mean=std::accumulate(x,x+length,0.)/size;
            for(std::size_t i=0;i<length;++i)within+=(x[i]-mean)*(x[i]-mean);
        }
        within/=static_cast<double>(chains)*(size-1);
        const auto average=std::accumulate(means.begin(),means.end(),0.)/static_cast<double>(chains);
        double between=0;
        for(const auto mean:means)between+=(mean-average)*(mean-average);
        variance=within*(size-1)/size+between/static_cast<double>(chains-1);
    }

    double rhat() const {
        return within>0?std::max(1.,std::sqrt(variance/within)):0.;
    }

    double correlation(std::size_t lag,Budget& budget) const {
        if(!lag)return 1;
        budget.tick(values.size());
        double lagCovariance=0;
        for(std::size_t chain=0;chain<means.size();++chain) {
            const auto* x=values.data()+chain*length;
            const auto mean=means[chain];
            for(std::size_t i=lag;i<length;++i)lagCovariance+=(x[i]-mean)*(x[i-lag]-mean);
        }
        lagCovariance/=static_cast<double>(values.size());
        return 1-(within-lagCovariance)/variance;
    }

    std::pair<double,bool> ess(std::size_t maxLag,Budget& budget) const {
        if(!(within>0&&variance>0))return {};
        // Geyer's paired initial-positive sequence, monotonized before summing.
        const auto maximum=std::min(maxLag,length-1);
        double sum=0,previous=std::numeric_limits<double>::infinity();
        bool cutByPositiveRule=false;
        std::size_t lag=0;
        for(;lag+1<=maximum;lag+=2) {
            const auto pair=correlation(lag,budget)+correlation(lag+1,budget);
            if(pair<=0) {cutByPositiveRule=true;break;}
            previous=std::min(previous,pair);
            sum+=previous;
        }
        const double tau=std::max(1.,-1+2*sum);
        return {static_cast<double>(values.size())/tau,!cutByPositiveRule&&maximum<length-1};
    }
};

void diagnostics(const MetropolisRequest& r,MetropolisResult& out,Budget& budget) {
    const auto half=r.draws/2,d=r.dimension;
    for(std::size_t coordinate=0;coordinate<d;++coordinate) {
        std::vector<double> original;
        original.reserve(r.chains*r.draws);
        for(std::size_t i=coordinate;i<out.samples.size();i+=d)original.push_back(out.samples[i]);
        auto ordered=original;
        budget.tick(ordered.size()*(8+std::bit_width(ordered.size())));
        std::sort(ordered.begin(),ordered.end());
        const auto low=quantile(ordered,.05),med=quantile(ordered,.5),high=quantile(ordered,.95);
        out.quantiles.insert(out.quantiles.end(),{low,med,high});
        std::vector<double> split;
        split.reserve(r.chains*half*2);
        for(std::size_t c=0;c<r.chains;++c) {
            const auto start=original.begin()+static_cast<std::ptrdiff_t>(c*r.draws);
            const auto end=start+static_cast<std::ptrdiff_t>(r.draws);
            split.insert(split.end(),start,start+static_cast<std::ptrdiff_t>(half));
            split.insert(split.end(),end-static_cast<std::ptrdiff_t>(half),end);
        }
        auto folded=split,tailsLow=split,tailsHigh=split;
        for(std::size_t i=0;i<split.size();++i) {
            folded[i]=finite(std::abs(static_cast<long double>(split[i])-med));
            tailsLow[i]=split[i]<=low;
            tailsHigh[i]=split[i]>=high;
        }
        const auto rank=ranks(split,budget),rankFolded=ranks(folded,budget);
        const SplitStatistics bulk(rank,half),fold(rankFolded,half),lower(tailsLow,half),upper(tailsHigh,half);
        const auto [bulkEss,bulkTruncated]=bulk.ess(r.diagnosticsLag,budget);
        const auto [lowEss,lowTruncated]=lower.ess(r.diagnosticsLag,budget);
        const auto [highEss,highTruncated]=upper.ess(r.diagnosticsLag,budget);
        const auto rhat=std::max(bulk.rhat(),fold.rhat());
        out.rhat.push_back(rhat);
        out.bulkEss.push_back(bulkEss);
        out.tailEss.push_back(std::min(lowEss,highEss));
        out.diagnosticsAvailable.push_back(rhat>0&&bulkEss>0&&lowEss>0&&highEss>0);
        out.essLagLimited.push_back(bulkTruncated||lowTruncated||highTruncated);
    }
}
}

MetropolisResult metropolis(const MetropolisRequest& request) {
    validate(request);
    Budget budget{request};
    MetropolisResult result;
    if(!request.logDensityGradient&&request.proposalCovariance.empty())
        result.proposalFactor.assign(request.proposalFactor.begin(),request.proposalFactor.end());
    else if(!request.logDensityGradient) {
        const auto d=request.dimension;
        budget.tick(8*d*d*d);
        result.proposalFactor=gaussianProposalFactor(request.proposalCovariance,d);
    }
    const auto count=request.chains*request.draws;
    result.samples.reserve(count*request.dimension);
    result.logDensity.reserve(count);
    result.chain.reserve(count);
    result.predictiveSamples.reserve(count*request.predictionSize);
    for(std::size_t chain=0;chain<request.chains;++chain) {
        if(request.logDensityGradient)drawHamiltonianChain(request,result,budget,chain);
        else if(request.slice)drawSliceChain(request,result,budget,chain);
        else drawChain(request,result,budget,chain);
    }
    moments(result.samples,request.dimension,result.mean,result.covariance,budget);
    diagnostics(request,result,budget);
    if(request.predictionSize)
        moments(result.predictiveSamples,request.predictionSize,result.predictiveMean,result.predictiveCovariance,budget);
    budget.tick(0);
    result.work=budget.work;
    return result;
}

} // namespace penta::inference::bayes