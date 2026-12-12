namespace gaussian_polynomial_shapley {

using quadratic_field::ExactMatrix;
using quadratic_field::Field;
using quadratic_field::Number;
using quadratic_field::exactIdentity;
using quadratic_field::readClosedRationalMatrix;
constexpr std::size_t inputLimit=5;
constexpr unsigned responseDegreeLimit=4;
constexpr std::size_t termLimit=96;
using MomentPowers=std::array<std::uint8_t,2*inputLimit>;

// Gaussian integration by parts gives the mixed-moment recurrence even
// when the joint replica law is singular.
class GaussianMoments {
public:
    GaussianMoments(Field& field,std::span<const Number> mean,const ExactMatrix& covariance)
        :field_(field),mean_(mean),covariance_(covariance) {}

    Number moment(MomentPowers powers) {
        field_.tick();
        if(const auto found=cache_.find(powers);found!=cache_.end())return found->second;
        const auto first=std::find_if(powers.begin(),powers.end(),[](auto power){return power!=0;});
        if(first==powers.end())return Number{1,0};
        const auto i=static_cast<std::size_t>(first-powers.begin());
        --powers[i];
        Number value;
        if(mean_[i]!=Number{})value=field_.multiply(mean_[i],moment(powers));
        for(std::size_t j=0;j<mean_.size();++j) {
            if(!powers[j]||covariance_(i,j)==Number{})continue;
            const Number count{powers[j],0};
            --powers[j];
            const auto factor=field_.multiply(count,covariance_(i,j));
            value=field_.add(value,field_.multiply(factor,moment(powers)));
            ++powers[j];
        }
        ++powers[i];
        cache_.emplace(powers,value);
        return value;
    }

private:
    Field& field_;
    std::span<const Number> mean_;
    const ExactMatrix& covariance_;
    std::map<MomentPowers,Number> cache_;
};

ExactMatrix sharedCovariance(Field& field,const ExactMatrix& covariance,std::size_t subset) {
    const auto n=covariance.rows;
    if(!subset)return ExactMatrix(n,n);
    if(subset==(std::size_t{1}<<n)-1)return covariance;
    std::vector<std::size_t> observed;
    for(std::size_t i=0;i<n;++i)if(subset&(std::size_t{1}<<i))observed.push_back(i);
    const auto s=observed.size();
    ExactMatrix within(s,s),cross(n,s),transposed(s,n);
    for(std::size_t i=0;i<s;++i)
        for(std::size_t j=0;j<s;++j)
            within(i,j)=covariance(observed[i],observed[j]);
    for(std::size_t i=0;i<n;++i)
        for(std::size_t j=0;j<s;++j)
            cross(i,j)=transposed(j,i)=covariance(i,observed[j]);
    const auto inverse=exactReduce(field,within);
    checkReduction(field,within,inverse);
    if(inverse.rref!=exactIdentity(s))throw Error(4,"A positive definite Gaussian marginal was singular.");
    auto shared=exactProduct(field,exactProduct(field,cross,inverse.transform),transposed);
    for(std::size_t i=0;i<s;++i)
        for(std::size_t j=0;j<n;++j)
            if(shared(observed[i],j)!=covariance(observed[i],j)||shared(j,observed[i])!=covariance(j,observed[i]))
                throw Error(4,"An exact Gaussian replica covariance lost an observed coordinate.");
    return shared;
}

MomentPowers powersOf(const Monomial& first,const Monomial& second,std::size_t n,bool replicas) {
    MomentPowers powers{};
    for(std::size_t i=0;i<n;++i) {
        powers[i]=first[i];
        powers[(replicas?n:0)+i]+=second[i];
    }
    return powers;
}

Number productMoment(Field& field,GaussianMoments& moments,const Polynomial& response,std::size_t n,bool replicas) {
    Number sum;
    for(const auto& [left,a]:response)
        for(const auto& [right,b]:response) {
            const auto weight=field.multiply(Number{a,0},Number{b,0});
            const auto term=field.multiply(weight,moments.moment(powersOf(left,right,n,replicas)));
            sum=field.add(sum,term);
        }
    return sum;
}

Json compute(Ring& ring,const Json& request) {
    auto& context=ring.context;
    const auto n=ring.ids.size();
    if(context.complex()||context.approximate()||!context.conditions().empty()||n<1||n>inputLimit||
       !request.at("entries").is_array()||request.at("entries").size()!=1)
        throw Error(1,"Polynomial Gaussian Shapley effects need an exact scalar polynomial and 1..5 input symbols.");
    const auto response=ring.polynomial(request.at("entries")[0]);
    if(response.size()>termLimit||std::any_of(response.begin(),response.end(),[](const auto& term){
        return degree(term.first)>responseDegreeLimit;
    }))throw Error(7,"Polynomial Gaussian Shapley effects support degree at most four and up to 96 monomials.");
    Field field(context);
    const auto covariance=readClosedRationalMatrix(context,request.at("covariance"),n,n);
    const auto mean=request.contains("mean")?readClosedRationalMatrix(context,request.at("mean"),n,1):ExactMatrix(n,1);
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"Use unconditional exact rational response and Gaussian parameters.");
    if(!positiveRationalDefinite(field,covariance))
        throw Error(1,"The exact Gaussian covariance must be symmetric positive definite.");

    GaussianMoments single(field,mean.entries,covariance);
    Number responseMean;
    for(const auto& [powers,coefficient]:response)
        responseMean=field.add(responseMean,field.multiply(Number{coefficient,0},single.moment(powersOf(powers,{},n,false))));
    const auto minusMeanSquare=field.negate(field.multiply(responseMean,responseMean));
    const auto variance=field.add(productMoment(field,single,response,n,false),minusMeanSquare);
    if(variance.scalar<0)throw Error(4,"An exact Gaussian response variance was negative.");

    const auto subsets=std::size_t{1}<<n;
    std::vector<Number> explained(subsets);
    ExactMatrix contributions(n,1),effects(n,variance!=Number{}?1:0);
    if(variance!=Number{}) {
        auto pairMean=mean.entries;
        pairMean.insert(pairMean.end(),mean.entries.begin(),mean.entries.end());
        for(std::size_t subset=0;subset<subsets;++subset) {
            const auto shared=sharedCovariance(field,covariance,subset);
            ExactMatrix joint(2*n,2*n);
            for(std::size_t i=0;i<n;++i)
                for(std::size_t j=0;j<n;++j) {
                    joint(i,j)=joint(n+i,n+j)=covariance(i,j);
                    joint(i,n+j)=joint(n+j,i)=shared(i,j);
                }
            GaussianMoments replica(field,pairMean,joint);
            explained[subset]=field.add(productMoment(field,replica,response,n,true),minusMeanSquare);
        }
        if(explained.front()!=Number{}||explained.back()!=variance)
            throw Error(4,"Exact Gaussian replica moments failed the empty and full subset identities.");
        finite_shapley::allocateExplainedVariance(field,explained,variance,contributions,effects);
    }
    auto output=exactMatrixRepresentation(context,field,effects);
    output.update(Json{{"execution","completed"},{"coverage","complete_for_declared_scope"},
        {"representation","exact_gaussian_polynomial_shapley_effects"},{"evidence","exact_identity_checked"},
        {"verification","exact_replica_moments_and_variance_allocation"},{"coefficient_domain","rational"},
        {"outcome",variance==Number{}?"constant_response":"attributed"},{"has_effects",variance==Number{}?0:1},
        {"input_count",n},{"subset_count",subsets},{"subsets_evaluated",variance==Number{}?0:subsets},
        {"response_mean",responseMean.scalar.str()},{"response_variance",variance.scalar.str()},
        {"variance_contributions",exactMatrixRepresentation(context,field,contributions)},
        {"text",variance==Number{}?"The response is constant and normalized effects are undefined.":
                                   "Exact Gaussian conditional variance contributions sum to the response variance."}});
    return output;
}

} // namespace gaussian_polynomial_shapley
