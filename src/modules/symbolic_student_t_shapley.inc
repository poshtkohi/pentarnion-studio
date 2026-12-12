namespace student_t_shapley {

using quadratic_field::ExactMatrix;
using quadratic_field::Field;
using quadratic_field::Number;
using quadratic_field::exactIdentity;
using quadratic_field::readClosedRationalMatrix;
constexpr auto inputLimit=gaussian_polynomial_shapley::inputLimit;

struct Quadratic {
    Number constant;
    ExactMatrix linear;
    ExactMatrix quadratic;
};

struct Moments {
    Number mean,variance;
};

struct ScaleMoments {
    Number first,second;
};

ExactMatrix transpose(const ExactMatrix& matrix) {
    ExactMatrix result(matrix.columns,matrix.rows);
    for(std::size_t i=0;i<matrix.rows;++i)
        for(std::size_t j=0;j<matrix.columns;++j)
            result(j,i)=matrix(i,j);
    return result;
}

Quadratic centerResponse(Field& exact,const Polynomial& response,const ExactMatrix& location) {
    const auto n=location.rows;
    Quadratic result{{},ExactMatrix(n,1),ExactMatrix(n,n)};
    for(const auto& [powers,coefficient]:response) {
        const auto order=degree(powers);
        if(order>2)throw Error(7,"Exact Student t Shapley effects support responses of degree at most two.");
        const Number value{coefficient,0};
        if(!order) {
            result.constant=value;
            continue;
        }
        std::array<std::size_t,2> axes{};
        std::size_t found=0;
        for(std::size_t i=0;i<n;++i)
            for(unsigned index=0;index<powers[i];++index)axes[found++]=i;
        const auto [i,j]=axes;
        if(order==1)result.linear(i,0)=value;
        else if(i==j)result.quadratic(i,i)=value;
        else result.quadratic(i,j)=result.quadratic(j,i)=exact.divide(value,Number{2,0});
    }
    const auto shifted=exactProduct(exact,result.quadratic,location);
    const auto locationRow=transpose(location);
    result.constant=exact.add(result.constant,exactProduct(exact,locationRow,result.linear)(0,0));
    result.constant=exact.add(result.constant,exactProduct(exact,locationRow,shifted)(0,0));
    for(std::size_t i=0;i<n;++i)
        result.linear(i,0)=exact.add(result.linear(i,0),exact.multiply(Number{2,0},shifted(i,0)));
    return result;
}

// For Z=sqrt(W)G, odd terms vanish and centered Gaussian Wick
// pairings supply the second and fourth moments exactly.
Moments evaluate(Field& exact,const Quadratic& response,const ExactMatrix& scatter,
                 const ScaleMoments& scale) {
    const auto product=exactProduct(exact,response.quadratic,scatter);
    Number trace,traceSquare;
    for(std::size_t i=0;i<scatter.rows;++i) {
        trace=exact.add(trace,product(i,i));
        for(std::size_t j=0;j<scatter.rows;++j)
            traceSquare=exact.add(traceSquare,exact.multiply(product(i,j),product(j,i)));
    }
    const auto covarianceOfScale=exact.add(scale.second,exact.negate(exact.multiply(scale.first,scale.first)));
    const auto linearVariance=exactProduct(exact,transpose(response.linear),
                                           exactProduct(exact,scatter,response.linear))(0,0);
    const auto quadraticVariance=exact.add(exact.multiply(exact.multiply(Number{2,0},scale.second),traceSquare),
        exact.multiply(covarianceOfScale,exact.multiply(trace,trace)));
    return {exact.add(response.constant,exact.multiply(scale.first,trace)),
            exact.add(exact.multiply(scale.first,linearVariance),quadraticVariance)};
}

Moments conditionalMoments(Field& exact,const Quadratic& response,const ExactMatrix& scatter,
                           const Number& dof,const ScaleMoments& scale,std::size_t subset) {
    const auto n=scatter.rows;
    std::vector<std::size_t> observed;
    for(std::size_t i=0;i<n;++i)
        if(subset&(std::size_t{1}<<i))observed.push_back(i);
    const auto s=observed.size();
    ExactMatrix marginal(s,s),cross(n,s);
    for(std::size_t i=0;i<n;++i)
        for(std::size_t j=0;j<s;++j)cross(i,j)=scatter(i,observed[j]);
    for(std::size_t i=0;i<s;++i)
        for(std::size_t j=0;j<s;++j)marginal(i,j)=cross(observed[i],j);
    const auto inverse=exactReduce(exact,marginal);
    checkReduction(exact,marginal,inverse);
    if(inverse.rref!=exactIdentity(s))throw Error(4,"A positive definite Student t scatter marginal was singular.");
    const auto regression=exactProduct(exact,cross,inverse.transform);
    auto schur=exactProduct(exact,regression,transpose(cross));
    for(std::size_t i=0;i<n;++i)
        for(std::size_t j=0;j<n;++j)schur(i,j)=exact.add(scatter(i,j),exact.negate(schur(i,j)));
    for(const auto i:observed)
        for(std::size_t j=0;j<n;++j)
            if(schur(i,j)!=Number{}||schur(j,i)!=Number{})
                throw Error(4,"The exact Student t Schur complement retained an observed coordinate.");

    // Conditional covariance is Schur * (dof + Mahalanobis distance)
    // / (dof + observed count - 2). This remains quadratic in the observations.
    Number trace;
    for(std::size_t i=0;i<n;++i)
        for(std::size_t j=0;j<n;++j)
            trace=exact.add(trace,exact.multiply(response.quadratic(i,j),schur(j,i)));
    const auto weight=exact.divide(trace,exact.add(dof,Number{Rational(s)-2,0}));
    const auto left=transpose(regression);
    Quadratic conditional{exact.add(response.constant,exact.multiply(dof,weight)),
        exactProduct(exact,left,response.linear),
        exactProduct(exact,left,exactProduct(exact,response.quadratic,regression))};
    for(std::size_t i=0;i<s;++i)
        for(std::size_t j=0;j<s;++j)
            conditional.quadratic(i,j)=exact.add(conditional.quadratic(i,j),exact.multiply(weight,inverse.transform(i,j)));
    return evaluate(exact,conditional,marginal,scale);
}

Json compute(Ring& ring,const Json& request) {
    auto& context=ring.context;
    const auto n=ring.ids.size();
    if(context.complex()||context.approximate()||!context.conditions().empty()||n<1||n>inputLimit||
       !request.at("entries").is_array()||request.at("entries").size()!=1)
        throw Error(1,"Exact Student t Shapley effects need one rational quadratic response and 1..5 input symbols.");
    Field exact(context);
    const auto scatter=readClosedRationalMatrix(context,request.at("scatter"),n,n);
    const auto location=request.contains("mean")?readClosedRationalMatrix(context,request.at("mean"),n,1):ExactMatrix(n,1);
    const Number dof{quadratic_field::rationalFromGraph(
        expressionGraph(context,quadratic_field::parseExact(context,request.at("dof")))),0};
    const auto response=centerResponse(exact,ring.polynomial(request.at("entries").front()),location);
    if(context.approximate()||!context.conditions().empty()||dof.scalar<=4)
        throw Error(1,"Use unconditional exact rational inputs and Student t degrees of freedom greater than four.");
    if(!positiveRationalDefinite(exact,scatter))
        throw Error(1,"The exact Student t scatter matrix must be symmetric positive definite.");
    const auto secondDenominator=exact.add(dof,Number{-2,0});
    const ScaleMoments scale{exact.divide(dof,secondDenominator),exact.divide(exact.multiply(dof,dof),
        exact.multiply(secondDenominator,exact.add(dof,Number{-4,0})))};
    const auto total=evaluate(exact,response,scatter,scale);
    if(total.variance.scalar<0)throw Error(4,"The exact Student t response variance was negative.");
    const auto subsets=std::size_t{1}<<n;
    const bool hasEffects=total.variance!=Number{};
    ExactMatrix contributions(n,1),effects(n,hasEffects?1:0),explained(subsets,1);
    if(hasEffects) {
        for(std::size_t subset=0;subset<subsets;++subset) {
            const auto conditional=conditionalMoments(exact,response,scatter,dof,scale,subset);
            if(conditional.mean!=total.mean||conditional.variance.scalar<0)
                throw Error(4,"An exact Student t subset failed its mean or variance identity.");
            explained(subset,0)=conditional.variance;
        }
        if(explained(0,0)!=Number{}||explained(subsets-1,0)!=total.variance)
            throw Error(4,"Exact Student t subset moments failed the empty and full subset identities.");
        finite_shapley::allocateExplainedVariance(exact,explained.entries,total.variance,contributions,effects);
    }
    auto report=exactMatrixRepresentation(context,exact,effects);
    report.update(Json{{"execution","completed"},{"coverage","complete_for_declared_scope"},
        {"representation","exact_student_t_quadratic_shapley_effects"},{"coefficient_domain","rational"},
        {"evidence","exact_identity_checked"},{"verification","exact_conditional_student_t_moments_and_variance_allocation"},
        {"outcome",hasEffects?"attributed":"constant_response"},{"has_effects",hasEffects?1:0},
        {"input_count",n},{"subset_count",subsets},{"subsets_evaluated",hasEffects?subsets:0},
        {"degrees_of_freedom",dof.scalar.str()},{"response_mean",total.mean.scalar.str()},
        {"response_variance",total.variance.scalar.str()},
        {"scale_moments",Json::array({scale.first.scalar.str(),scale.second.scalar.str()})},
        {"explained_variances",exactMatrixRepresentation(context,exact,explained)},
        {"variance_contributions",exactMatrixRepresentation(context,exact,contributions)},
        {"text",hasEffects?"Exact Student t conditional variance contributions sum to the response variance.":
                           "The response is constant and normalized effects are undefined."}});
    return report;
}

} // namespace student_t_shapley
