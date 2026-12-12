#include "discrete_bayes.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <utility>

namespace penta::inference::bayes {
namespace {

struct Sum {
    long double total=0, lost=0;
    void add(long double value) {
        const auto corrected=value-lost;
        const auto next=total+corrected;
        lost=(next-total)-corrected;
        total=next;
    }
};

double asDouble(long double value) {
    if(!std::isfinite(value)||std::abs(value)>std::numeric_limits<double>::max())
        throw Error(ErrorKind::Arithmetic,"The finite-support Bayesian result exceeds the real output range.");
    return static_cast<double>(value);
}

constexpr long double designTolerance=1e-12L;

// The affine correction cancels in the total KL sum and removes cancellation
// in individual terms. This is the same contribution used by one-step design.
long double divergenceTerm(long double probability,long double marginal) {
    if(probability==0)return marginal;
    const auto delta=probability-marginal;
    if(std::abs(delta)<1e-4L*marginal) {
        const auto x=delta/marginal;
        return marginal*x*x*(1.0L/2-x/6+x*x/12-x*x*x/20+x*x*x*x/30);
    }
    return std::max(0.0L,probability*(std::log(probability)-std::log(marginal))-delta);
}

bool active(const Request& q,std::size_t i) {
    return q.prior[i]>0&&(q.impossible.empty()||q.impossible[i]==0);
}

void validate(const Request& q) {
    const auto n=q.prior.size(),d=q.candidateColumns;
    if(!n||n>100'000||q.logLikelihood.size()!=n||(!q.impossible.empty()&&q.impossible.size()!=n))
        throw Error(ErrorKind::Input,"Use matched real prior and log-likelihood vectors with 1 to 100000 entries.");
    if(d>32||q.candidates.size()!=n*d)
        throw Error(ErrorKind::Input,"Candidate values require one finite real row per weight and up to 32 columns.");
    if(q.candidates.size()>2'000'000)
        throw Error(ErrorKind::Resource,"Candidate values exceed the 1000000-coordinate limit.");
}

void charge(const Request& q,Result& result,std::size_t amount) {
    if(q.cancelled&&q.cancelled())throw Error(ErrorKind::Cancelled,"Bayesian update cancelled.");
    if(amount>q.maximumWork-result.work)
        throw Error(ErrorKind::Resource,"Finite-support Bayesian work exceeds its configured limit.");
    if(q.charge)q.charge(amount);
    result.work+=amount;
}

void moments(const Request& q,Result& result,const std::vector<long double>& mass) {
    const auto n=mass.size(),d=q.candidateColumns;
    if(!d)return;
    std::vector<long double> scale(d),centered(d);
    std::vector<Sum> means(d),cov(d*d);
    for(std::size_t i=0;i<n;++i) {
        charge(q,result,2*d+1);
        for(std::size_t j=0;j<d;++j) {
            const auto x=q.candidates[i*d+j];
            if(!std::isfinite(x))throw Error(ErrorKind::Input,"Candidate coordinates must be finite.");
            if(mass[i]>0)scale[j]=std::max(scale[j],std::abs(static_cast<long double>(x)));
        }
    }
    const auto normalized=[&](std::size_t i,std::size_t j){
        return scale[j]==0 ? 0.0L : static_cast<long double>(q.candidates[i*d+j])/scale[j];
    };
    for(std::size_t i=0;i<n;++i) {
        charge(q,result,2*d+1);
        if(mass[i]==0)continue;
        for(std::size_t j=0;j<d;++j)
            means[j].add(mass[i]*normalized(i,j));
    }
    result.mean.resize(d);
    for(std::size_t j=0;j<d;++j) {
        // Each normalized coordinate is in [-1,1], including its exact average.
        means[j].total=std::clamp(means[j].total,-1.0L,1.0L);
        result.mean[j]=asDouble(means[j].total*scale[j]);
    }
    for(std::size_t i=0;i<n;++i) {
        charge(q,result,d*(d+1)+2*d+1);
        if(mass[i]==0)continue;
        for(std::size_t j=0;j<d;++j)centered[j]=normalized(i,j)-means[j].total;
        for(std::size_t j=0;j<d;++j)
            for(std::size_t k=0;k<=j;++k)
                cov[j*d+k].add(mass[i]*centered[j]*centered[k]);
    }
    result.covariance.resize(d*d);
    for(std::size_t j=0;j<d;++j)for(std::size_t k=0;k<=j;++k) {
        const auto value=asDouble((cov[j*d+k].total*std::min(scale[j],scale[k]))*std::max(scale[j],scale[k]));
        result.covariance[j*d+k]=result.covariance[k*d+j]=value;
    }
}

} // namespace

Result update(const Request& q) {
    validate(q);
    Result result;
    const auto n=q.prior.size(),d=q.candidateColumns;
    const auto perCandidate=12+(d?d*(d+1)+6*d+3:0);
    if(n>q.maximumWork/perCandidate)
        throw Error(ErrorKind::Resource,"Finite-support Bayesian work exceeds its configured limit.");

    double maximumPrior=0;
    double likelihoodShift=-std::numeric_limits<double>::infinity();
    for(std::size_t i=0;i<n;++i) {
        charge(q,result,4);
        const auto weight=q.prior[i],likelihood=q.logLikelihood[i];
        const auto excluded=q.impossible.empty()?0:q.impossible[i];
        if(!std::isfinite(weight)||weight<0||!std::isfinite(likelihood)||(excluded!=0&&excluded!=1))
            throw Error(ErrorKind::Input,"Prior weights must be nonnegative and finite, log-likelihoods finite, and masks zero or one.");
        maximumPrior=std::max(maximumPrior,weight);
        if(active(q,i)) {
            likelihoodShift=std::max(likelihoodShift,likelihood);
            ++result.eligible;
        }
    }
    if(maximumPrior==0)
        throw Error(ErrorKind::Input,"At least one prior weight must be positive.");
    if(!result.eligible)
        throw Error(ErrorKind::Input,"The data have zero likelihood throughout the positive prior support.");

    const auto logPriorShift=std::log(static_cast<long double>(maximumPrior));
    const auto negativeInfinity=-std::numeric_limits<long double>::infinity();
    std::vector<long double> prior(n),score(n,negativeInfinity);
    Sum priorSum;
    long double scoreShift=negativeInfinity;
    for(std::size_t i=0;i<n;++i) {
        charge(q,result,4);
        if(q.prior[i]==0)continue;
        const auto relativePrior=std::log(static_cast<long double>(q.prior[i]))-logPriorShift;
        prior[i]=std::exp(relativePrior);
        priorSum.add(prior[i]);
        if(!active(q,i))continue;
        // Shift the likelihood before adding the log prior. A huge common
        // likelihood offset must not make distinct prior weights look equal.
        score[i]=relativePrior+(static_cast<long double>(q.logLikelihood[i])-likelihoodShift);
        if(score[i]>scoreShift) {
            scoreShift=score[i];
            result.mapIndex=i+1;
        }
    }

    Sum scoreSum;
    for(auto& value:score) {
        charge(q,result,2);
        value=std::exp(value-scoreShift);
        scoreSum.add(value);
    }
    result.prior.resize(n);
    result.posterior.resize(n);
    Sum roundedSum,squares,entropy;
    for(std::size_t i=0;i<n;++i) {
        charge(q,result,2);
        result.prior[i]=asDouble(prior[i]/priorSum.total);
        score[i]/=scoreSum.total;
        result.posterior[i]=asDouble(score[i]);
        roundedSum.add(result.posterior[i]);
        squares.add(score[i]*score[i]);
        if(score[i]>0)entropy.add(-score[i]*std::log(score[i]));
        if(result.posterior[i]==0&&active(q,i))++result.roundedZero;
    }
    // A normalized weighted average of likelihoods is at most the largest
    // likelihood. Clamp a positive roundoff correction before adding its shift.
    const auto evidenceCorrection=std::min(0.0L,scoreShift+std::log(scoreSum.total)-std::log(priorSum.total));
    result.logEvidence=asDouble(static_cast<long double>(likelihoodShift)+evidenceCorrection);
    result.entropy=asDouble(entropy.total);
    result.effectiveCount=asDouble(1/squares.total);
    result.normalizationError=asDouble(std::abs(roundedSum.total-1));
    moments(q,result,score);
    return result;
}

DesignResult design(const DesignRequest& q) {
    constexpr std::size_t maxEntries=1'000'000;
    const auto probabilityTolerance=designTolerance;
    const auto n=q.prior.size();
    if(n<1||n>4096||q.designs<1||q.designs>64||q.outcomes<1||q.outcomes>32||
       q.likelihoods.size()!=n*q.designs*q.outcomes||q.likelihoods.size()>maxEntries)
        throw Error(ErrorKind::Input,"Use up to 4096 hypotheses, 64 designs and 32 outcomes with a bounded likelihood table.");
    DesignResult result;
    const auto tick=[&](std::size_t amount) {
        if(q.cancelled&&q.cancelled())throw Error(ErrorKind::Cancelled,"Bayesian design cancelled.");
        if(amount>q.maximumWork-result.work)
            throw Error(ErrorKind::Resource,"Bayesian design exceeded its work allowance.");
        if(q.charge)q.charge(amount);
        result.work+=amount;
    };
    tick(4*n);
    double maximum=0;
    for(const auto weight:q.prior) {
        if(!std::isfinite(weight)||weight<0)
            throw Error(ErrorKind::Input,"Prior weights must be finite and nonnegative.");
        maximum=std::max(maximum,weight);
    }
    if(maximum==0)throw Error(ErrorKind::Input,"A Bayesian design needs positive prior mass.");
    std::vector<long double> prior(n),totals(n);
    Sum mass,entropy;
    for(std::size_t i=0;i<n;++i) {
        prior[i]=static_cast<long double>(q.prior[i])/maximum;
        mass.add(prior[i]);
    }
    for(auto& weight:prior) {
        weight/=mass.total;
        if(weight>0)entropy.add(-weight*std::log(weight));
    }
    result.priorEntropy=asDouble(entropy.total);
    const auto columnStride=q.designs*q.outcomes;
    for(std::size_t d=0;d<q.designs;++d) {
        const auto row=[&](std::size_t i) {
            return q.likelihoods.subspan(i*columnStride+d*q.outcomes,q.outcomes);
        };
        std::vector<Sum> predicted(q.outcomes);
        for(std::size_t i=0;i<n;++i) {
            tick(3*q.outcomes+1);
            Sum total;
            for(const double p:row(i)) {
                if(!std::isfinite(p)||p<0||p>1)
                    throw Error(ErrorKind::Input,"Each likelihood must be a finite probability between zero and one.");
                total.add(p);
            }
            if(std::abs(total.total-1)>probabilityTolerance)
                throw Error(ErrorKind::Input,"Each hypothesis and design must supply a complete normalized distribution.");
            totals[i]=total.total;
            for(std::size_t j=0;j<q.outcomes;++j)
                predicted[j].add(prior[i]*(row(i)[j]/totals[i]));
        }
        Sum gain;
        for(std::size_t i=0;i<n;++i) {
            tick(3*q.outcomes+1);
            if(prior[i]==0)continue;
            for(std::size_t j=0;j<q.outcomes;++j) {
                const auto marginal=predicted[j].total;
                if(marginal==0)continue;
                const auto probability=row(i)[j]/totals[i];
                gain.add(prior[i]*divergenceTerm(probability,marginal));
            }
        }
        if(gain.total>entropy.total+probabilityTolerance)
            throw Error(ErrorKind::Arithmetic,"Information gain exceeded prior entropy.");
        const auto information=std::min(entropy.total,gain.total);
        result.information.push_back(asDouble(information));
        result.expectedEntropy.push_back(asDouble(entropy.total-information));
        for(const auto& item:predicted)result.predictive.push_back(asDouble(item.total));
    }
    result.bestIndex=static_cast<std::size_t>(std::max_element(result.information.begin(),result.information.end())-
                                             result.information.begin())+1;
    return result;
}

namespace {

using History=std::vector<std::uint16_t>;

struct Decision {
    long double information=0,entropy=0;
    std::size_t design=0;
};

struct DesignOutcome {
    std::vector<long double> posterior;
    long double probability=0,information=0;
};

class AdaptiveDesign {
public:
    AdaptiveDesign(const AdaptiveDesignRequest& request,DesignResult validation)
        :request_(request),n_(request.design.prior.size()),d_(request.design.designs),
         o_(request.design.outcomes),rootGains_(d_),model_(request.design.likelihoods.size()),prior_(n_) {
        result_.work=validation.work;
        result_.priorEntropy=validation.priorEntropy;
        tick(n_+2*model_.size());
        const auto maxPrior=*std::max_element(request_.design.prior.begin(),request_.design.prior.end());
        Sum total;
        for(std::size_t i=0;i<n_;++i) {
            prior_[i]=static_cast<long double>(request_.design.prior[i])/maxPrior;
            total.add(prior_[i]);
            for(std::size_t j=0;j<d_;++j) {
                const auto first=(i*d_+j)*o_;
                Sum row;
                for(std::size_t k=0;k<o_;++k)row.add(request_.design.likelihoods[first+k]);
                for(std::size_t k=0;k<o_;++k)model_[first+k]=request_.design.likelihoods[first+k]/row.total;
            }
        }
        for(auto& weight:prior_)weight/=total.total;
    }

    AdaptiveDesignResult run() {
        const auto choice=choose(prior_,{},0);
        result_.bestIndex=choice.design==d_?0:choice.design+1;
        result_.information=asDouble(choice.information);
        result_.expectedEntropy=asDouble(choice.entropy-choice.information);
        for(const auto score:rootGains_)result_.rootInformation.push_back(asDouble(score));
        emit(prior_,{},0,0,0,1);
        return std::move(result_);
    }

private:
    void tick(std::size_t work) {
        const auto& budget=request_.design;
        if(budget.cancelled&&budget.cancelled())throw Error(ErrorKind::Cancelled,"Adaptive Bayesian design cancelled.");
        if(work>budget.maximumWork-result_.work)
            throw Error(ErrorKind::Resource,"Adaptive Bayesian design exceeded its work allowance.");
        if(budget.charge)budget.charge(work);
        result_.work+=work;
    }

    DesignOutcome outcome(std::span<const long double> belief,std::size_t designIndex,std::size_t observed) {
        tick(6*n_);
        DesignOutcome result{std::vector<long double>(n_)};
        Sum probability;
        for(std::size_t i=0;i<n_;++i) {
            result.posterior[i]=belief[i]*model_[(i*d_+designIndex)*o_+observed];
            probability.add(result.posterior[i]);
        }
        result.probability=probability.total;
        if(result.probability>0) {
            Sum contribution;
            for(std::size_t i=0;i<n_;++i) {
                result.posterior[i]/=result.probability;
                if(belief[i]>0)contribution.add(belief[i]*divergenceTerm(
                    model_[(i*d_+designIndex)*o_+observed],result.probability));
            }
            result.information=contribution.total;
        }
        return result;
    }

    History childHistory(History history,std::size_t experiment,std::size_t observed) const {
        const auto code=static_cast<std::uint16_t>(experiment*o_+observed);
        history.insert(std::upper_bound(history.begin(),history.end(),code),code);
        return history;
    }

    Decision choose(std::span<const long double> belief,const History& history,std::uint64_t used) {
        tick(1);
        if(const auto prior=decisions_.find(history);prior!=decisions_.end())return prior->second;
        Sum entropy;
        tick(2*n_);
        for(const auto weight:belief)
            if(weight>0)entropy.add(-weight*std::log(weight));
        Decision best{0,std::max(0.0L,entropy.total),d_};
        if(history.size()<request_.horizon&&best.entropy>0) {
            for(std::size_t j=0;j<d_;++j) {
                if(!request_.repeat&&(used&(UINT64_C(1)<<j)))continue;
                Sum value,mass;
                for(std::size_t k=0;k<o_;++k) {
                    const auto branch=outcome(belief,j,k);
                    mass.add(branch.probability);
                    if(branch.probability==0)continue;
                    const auto child=choose(branch.posterior,childHistory(history,j,k),used|(UINT64_C(1)<<j));
                    value.add(branch.information+branch.probability*child.information);
                }
                if(std::abs(mass.total-1)>designTolerance||value.total>best.entropy+designTolerance)
                    throw Error(ErrorKind::Arithmetic,"The adaptive policy failed its probability or entropy check.");
                const auto gain=std::min(best.entropy,value.total);
                if(history.empty())rootGains_[j]=gain;
                if(best.design==d_||gain>best.information) {
                    best.information=gain;
                    best.design=j;
                }
            }
        }
        if(decisions_.size()>=250'000)
            throw Error(ErrorKind::Resource,"Adaptive Bayesian design exceeded its distinct-history budget.");
        decisions_.emplace(history,best);
        return best;
    }

    void emit(std::span<const long double> belief,const History& history,std::uint64_t used,
              std::size_t parent,std::size_t observed,long double probability) {
        tick(8);
        if(result_.nodeCount==request_.maximumPolicyNodes)
            throw Error(ErrorKind::Resource,"The optimal policy exceeds the configured output node count.");
        const auto decision=choose(belief,history,used);
        const auto row=++result_.nodeCount;
        const std::size_t designIndex=decision.design==d_?0:decision.design+1;
        const std::array<double,8> values{static_cast<double>(row),static_cast<double>(parent),
            static_cast<double>(observed),static_cast<double>(designIndex),static_cast<double>(history.size()),
            asDouble(probability),asDouble(decision.entropy),asDouble(decision.information)};
        result_.policy.insert(result_.policy.end(),values.begin(),values.end());
        if(!designIndex)return;
        for(std::size_t k=0;k<o_;++k) {
            const auto branch=outcome(belief,decision.design,k);
            if(branch.probability>0)
                emit(branch.posterior,childHistory(history,decision.design,k),used|(UINT64_C(1)<<decision.design),
                    row,k+1,branch.probability);
        }
    }

    const AdaptiveDesignRequest& request_;
    std::size_t n_,d_,o_;
    std::vector<long double> rootGains_,model_,prior_;
    std::map<History,Decision> decisions_;
    AdaptiveDesignResult result_;
};

} // namespace

AdaptiveDesignResult adaptiveDesign(const AdaptiveDesignRequest& request) {
    if(request.horizon<1||request.horizon>6||
       (!request.repeat&&request.horizon>request.design.designs)||
       !request.maximumPolicyNodes||request.maximumPolicyNodes>16384)
        throw Error(ErrorKind::Input,"Use a horizon from one to six, enough distinct designs for that horizon, and a bounded policy output.");
    return AdaptiveDesign(request,design(request.design)).run();
}

} // namespace penta::inference::bayes

