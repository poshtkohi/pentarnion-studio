// Conditional variance for continuous, dependent polynomial densities on a rational box.
namespace polynomial_density_shapley {
using model_box::Box;
using model_box::Interval;

class Moments {
public:
    Moments(Ring& ring,const Box& box):ring_(ring),box_(box),cache_(box.size()) {}

    Polynomial project(const Polynomial& polynomial,std::size_t kept) {
        auto output=ring_.zero();
        for(const auto& [monomial,coefficient]:polynomial) {
            auto powers=monomial;
            Rational value=coefficient;
            for(std::size_t i=0;i<box_.size();++i)if(!(kept&(std::size_t{1}<<i))) {
                value*=one(i,powers[i]);
                powers[i]=0;
            }
            ring_.addTerm(output,powers,value);
        }
        return output;
    }

    Rational integrate(const Polynomial& polynomial,std::size_t active) {
        Rational output=0;
        for(const auto& [powers,coefficient]:polynomial) {
            Rational value=coefficient;
            for(std::size_t i=0;i<box_.size();++i)
                if(active&(std::size_t{1}<<i))value*=one(i,powers[i]);
            output+=value;
            checkCoefficient(output);
        }
        return output;
    }

private:
    const Rational& one(std::size_t i,unsigned power) {
        auto [record,inserted]=cache_[i].try_emplace(power);
        if(inserted) {
            const auto upper=scalarPower(ring_,box_[i].upper,power+1);
            const auto lower=scalarPower(ring_,box_[i].lower,power+1);
            record->second=(upper-lower)/Rational(power+1);
        }
        return record->second;
    }

    Ring& ring_;
    const Box& box_;
    std::vector<std::map<unsigned,Rational>> cache_;
};

bool boundedPolynomial(const Polynomial& value) {
    return value.size()<=128&&std::ranges::all_of(value,[](const auto& item){return degree(item.first)<=6;});
}

Json solve(Ring& ring,const Json& request) {
    const auto n=ring.ids.size();
    const auto box=model_box::read(ring,request,true);
    const auto& entries=request.at("entries");
    if(ring.context.approximate()||ring.context.complex()||!entries.is_array()||entries.size()!=1||
       !request.contains("density"))
        throw Error(1,"Supply an exact polynomial response, density and rational support box.");
    const auto response=ring.polynomial(entries.at(0));
    const auto density=ring.polynomial(request.at("density"));
    if(ring.context.approximate()||!ring.context.conditions().empty())
        throw Error(1,"A polynomial density and response must be unconditional exact rationals.");
    if(!boundedPolynomial(response)||!boundedPolynomial(density))
        throw Error(7,"Polynomial density sensitivity supports degrees at most six and 128 terms per input.");
    const auto depth=model_box::subdivisionDepth(request,5);
    const auto requireExact=request.value("require_exact",0);
    if(requireExact!=0&&requireExact!=1)throw Error(1,"require_exact must be zero or one.");
    const auto all=(std::size_t{1}<<n)-1;
    const auto cells=model_box::partition(box,all,depth);
    auto report=status("unchecked","continuous_polynomial_density_on_rational_box_with_exact_or_interval_coalitions");
    report["input_count"]=n;
    report["subset_count"]=all+1;
    report["certified_density_boxes"]=0;
    report["exact_subset_count"]=0;
    report["subsets_evaluated"]=0;
    report["has_effects"]=0;
    report["outcome"]="density_domain_unresolved";
    for(const auto& cell:cells) {
        const auto value=model_box::bounds(ring,density,cell);
        if(value.upper<0) {
            report["outcome"]="negative_density_witness";
            report["verification"]="algebraic_certificate_verified";
            return report;
        }
        if(value.lower<0)return report;
        report["certified_density_boxes"]=report.at("certified_density_boxes").get<std::size_t>()+1;
    }
    Moments support(ring,box);
    const Rational mass=support.integrate(density,all);
    if(mass<=0)throw Error(1,"Polynomial density must have strictly positive total mass.");
    const Rational mean=support.integrate(ring.multiply(response,density),all)/mass;
    auto centered=response;
    ring.addTerm(centered,{},-mean);
    const auto centeredDensity=ring.multiply(centered,density);
    const Rational variance=support.integrate(ring.multiply(centered,centeredDensity),all)/mass;
    if(variance<0)throw Error(4,"The exact centered response variance was negative.");
    report["density_mass"]=mass.str();
    report["response_mean"]=mean.str();
    report["response_variance"]=variance.str();
    if(variance==0) {
        report["outcome"]="constant_response";
        report["verification"]="algebraic_certificate_verified";
        return report;
    }
    std::vector<Interval> explained(all+1,{0,0});
    explained.back()={variance,variance};
    std::size_t exact=2;
    std::size_t evaluated=2;
    report["outcome"]="conditional_marginal_unresolved";
    for(std::size_t subset=1;subset<all;++subset) {
        const auto marginal=support.project(density,subset);
        const auto moment=support.project(centeredDensity,subset);
        if(marginal.empty())throw Error(4,"A positive-mass density had an identically zero marginal.");
        const auto square=ring.multiply(moment,moment);
        const auto division=ring.divide(square,{marginal});
        if(division.remainder.empty()) {
            const Rational value=support.integrate(division.quotients.front(),subset)/mass;
            if(value<0||value>variance)
                throw Error(4,"An exact conditional variance escaped its proven variance range.");
            explained[subset]={value,value};
            ++exact;
            ++evaluated;
            continue;
        }
        if(requireExact) {
            report["outcome"]="nonpolynomial_coalition_moment";
            report["exact_subset_count"]=exact;
            report["subsets_evaluated"]=evaluated;
            return report;
        }
        Interval bound{0,0};
        for(const auto& cell:model_box::partition(box,subset,depth)) {
            const auto densityBounds=model_box::bounds(ring,marginal,cell);
            if(densityBounds.lower<=0) {
                report["exact_subset_count"]=exact;
                report["subsets_evaluated"]=evaluated;
                return report;
            }
            Moments local(ring,cell);
            const auto numerator=local.integrate(square,subset);
            if(numerator<0)throw Error(4,"An exact integrated conditional square was negative.");
            bound.lower+=numerator/densityBounds.upper;
            bound.upper+=numerator/densityBounds.lower;
            checkCoefficient(bound.lower);
            checkCoefficient(bound.upper);
        }
        bound.lower/=mass;
        bound.upper/=mass;
        bound.upper=std::min(bound.upper,variance);
        if(bound.upper<bound.lower)
            throw Error(4,"An exact conditional-variance enclosure escaped the variance range.");
        explained[subset]=std::move(bound);
        ++evaluated;
    }
    report["exact_subset_count"]=exact;
    report["subsets_evaluated"]=evaluated;
    auto subsetEvidence=Json::array();
    for(std::size_t subset=0;subset<=all;++subset)
        subsetEvidence.push_back({{"mask",subset},{"lower",explained[subset].lower.str()},{"upper",explained[subset].upper.str()}});
    report["subset_variances"]=std::move(subsetEvidence);
    report["has_effects"]=1;
    if(exact==all+1) {
        quadratic_field::Field exactField(ring.context);
        std::vector<quadratic_field::Number> values;
        for(const auto& interval:explained)values.push_back({interval.lower,0});
        quadratic_field::ExactMatrix contributions(n,1),effects(n,1);
        finite_shapley::allocateExplainedVariance(exactField,values,{variance,0},contributions,effects);
        report.update(quadratic_field::exactMatrixRepresentation(ring.context,exactField,effects));
        report["variance_contributions"]=quadratic_field::exactMatrixRepresentation(ring.context,exactField,contributions);
        report["outcome"]="attributed";
        report["verification"]="algebraic_certificate_verified";
        return report;
    }
    std::vector<Interval> allocation(n,{0,0});
    std::vector<std::size_t> binomial(n,1);
    for(std::size_t k=1;k<n;++k)binomial[k]=binomial[k-1]*(n-k)/k;
    for(std::size_t i=0;i<n;++i)for(std::size_t subset=0;subset<=all;++subset) {
        const auto bit=std::size_t{1}<<i;
        if(subset&bit)continue;
        const auto& before=explained[subset];
        const auto& after=explained[subset|bit];
        const auto weight=n*binomial[std::popcount(subset)];
        const Rational low=after.lower-before.upper,high=after.upper-before.lower;
        if(high<0)throw Error(4,"Conditional-variance enclosure contradicted subset monotonicity.");
        allocation[i].lower+=std::max(Rational(0),low)/Rational(weight);
        allocation[i].upper+=std::min(variance,high)/Rational(weight);
    }
    Rational sumLow=0,sumHigh=0;
    for(const auto& interval:allocation) {
        sumLow+=interval.lower;
        sumHigh+=interval.upper;
    }
    if(sumLow>variance||sumHigh<variance)
        throw Error(4,"The allocation enclosures contradicted the exact variance sum.");
    std::vector<Interval> normalized;
    for(auto& interval:allocation) {
        const Rational bySumLow=variance-(sumHigh-interval.upper);
        const Rational bySumHigh=variance-(sumLow-interval.lower);
        interval.lower=std::max(interval.lower,bySumLow);
        interval.upper=std::min(interval.upper,bySumHigh);
        if(interval.upper<interval.lower)throw Error(4,"A Shapley allocation bound crossed its opposite endpoint.");
        normalized.push_back({interval.lower/variance,interval.upper/variance});
    }
    report.update(model_box::matrix(normalized));
    report["variance_contributions"]=model_box::matrix(allocation);
    report["outcome"]="attribution_enclosed";
    report["verification"]="interval_certified";
    return report;
}
} // namespace polynomial_density_shapley
