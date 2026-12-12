// Included after the scalar DAG and shared MPFR instruction evaluator.
#ifdef PENTA_HAVE_MPFR
namespace {

std::string mpLinearShort(mpfr_srcptr value) {
    std::array<char,96> buffer{};
    const auto length=mpfr_snprintf(buffer.data(),buffer.size(),"%.7RNg",value);
    if(length<0||static_cast<std::size_t>(length)>=buffer.size())return "unavailable";
    return {buffer.data(),static_cast<std::size_t>(length)};
}

} // namespace
#endif

nlohmann::json ScalarContext::solveMpLinear(const Matrix& coefficients,const Matrix& rhs,unsigned digits) {
#ifdef PENTA_HAVE_MPFR
    using Json=nlohmann::json;
    const auto n=coefficients.size();
    const auto rhsWidth=rhs.empty()?0:rhs.front().size();
    if(complex()||n<1||n>16||rhs.size()!=n||rhsWidth<1||rhsWidth>16||
       std::any_of(coefficients.begin(),coefficients.end(),[n](const auto& row){return row.size()!=n;})||
       std::any_of(rhs.begin(),rhs.end(),[rhsWidth](const auto& row){return row.size()!=rhsWidth;}))
        throw Error(1,"MPFR solve needs a real 1..16 square coefficient matrix and a matching RHS.");
    const auto bits=workingBits(digits);
    const auto guardBits=bits+48;
    std::vector<Expr> entries;
    entries.reserve(n*(n+rhsWidth));
    for(const auto& row:coefficients)entries.insert(entries.end(),row.begin(),row.end());
    for(const auto& row:rhs)entries.insert(entries.end(),row.begin(),row.end());
    if(std::any_of(entries.begin(),entries.end(),[&](const auto& entry){return !symbols(entry).empty();}))
        throw Error(1,"MPFR matrix entries must be closed real scalar expressions.");
    auto working=mpOdeVector(entries.size(),bits);
    auto guarded=mpOdeVector(entries.size(),guardBits);
    MpOdeTape pointTape(*this,bits,entries,{},{},conditions());
    MpOdeTape guardTape(*this,guardBits,entries,{},{},conditions());
    pointTape.run({},working);
    guardTape.run({},guarded);

    auto roundedA=mpOdeVector(n*n,bits);
    auto roundedB=mpOdeVector(n*rhsWidth,bits);
    auto sourceA=mpOdeVector(n*n,guardBits);
    auto sourceB=mpOdeVector(n*rhsWidth,guardBits);
    for(std::size_t i=0;i<n*n;++i) {
        mpfr_set(roundedA[i].value,working[i].value,rounding);
        mpfr_set(sourceA[i].value,guarded[i].value,rounding);
    }
    for(std::size_t i=0;i<n*rhsWidth;++i) {
        mpfr_set(roundedB[i].value,working[n*n+i].value,rounding);
        mpfr_set(sourceB[i].value,guarded[n*n+i].value,rounding);
    }

    MpFloat scale(guardBits),rankThreshold(guardBits),roundoff(guardBits);
    mpMatrixNorm(scale.value,roundedA,n,n);
    mpLinearRankThreshold(rankThreshold.value,roundoff.value,scale.value,bits,n);
    MpLinearFactors lu(n,bits);
    copyMpOdeVector(lu.values,roundedA);
    lu.factor(*this,rankThreshold.value);
    const auto pointSource=[&](mpfr_srcptr value) {return source(storePoint(*this,value));};
    Json result={{"execution","completed"},{"representation","mpfr_matrix"},{"outcome","singular_at_working_precision"},
        {"evidence","unchecked"},{"verification","unchecked"},{"coverage","partial"},{"method","MPFR complete-pivot LU"},
        {"working_digits",digits},{"bit_precision",bits},{"diagnostic_bit_precision",guardBits},{"rounding","nearest_even"},
        {"estimated_numerical_rank",lu.numericalRank},{"nonzero_elimination_pivots",lu.nonzeroPivots},
        {"numerical_rank_threshold",pointSource(rankThreshold.value)},
        {"input_matrix",{{"rows",n},{"rhs_columns",rhsWidth}}},
        {"conditions",Json::array()},{"entries",Json::array()},{"rows",0},{"columns",0}};
    auto guards=Json::array();
    for(const auto& guard:conditions())
        guards.push_back({{"relation",guard.relation},{"expression",source(guard.expression)}});
    result["provenance_conditions"]=std::move(guards);
    if(lu.nonzeroPivots!=n) {
        result["text"]="MPFR elimination encountered a zero pivot at the requested working precision.";
        return result;
    }

    auto solution=mpOdeVector(n*rhsWidth,bits);
    auto identity=mpOdeVector(n*n,bits);
    auto inverse=mpOdeVector(n*n,bits);
    for(std::size_t i=0;i<n;++i)mpfr_set_ui(identity[i*n+i].value,1,rounding);
    lu.solve(*this,roundedB,rhsWidth,solution);
    lu.solve(*this,identity,n,inverse);

    MpFloat residual(guardBits),residualWorking(guardBits),inverseDefect(guardBits);
    MpFloat rhsNorm(guardBits),sourceNorm(guardBits),solutionNorm(guardBits),backwardError(guardBits);
    MpFloat inverseNorm(guardBits),condition(guardBits),reciprocalCondition(guardBits),amplification(guardBits);
    MpFloat backwardThreshold(guardBits);
    mpLinearDefect(*this,residual.value,sourceA,solution,sourceB,n,rhsWidth);
    mpLinearDefect(*this,residualWorking.value,roundedA,solution,roundedB,n,rhsWidth);
    mpLinearDefect(*this,inverseDefect.value,roundedA,inverse,identity,n,n);
    mpMatrixNorm(sourceNorm.value,sourceA,n,n);
    mpMatrixNorm(solutionNorm.value,solution,n,rhsWidth);
    mpMatrixNorm(rhsNorm.value,sourceB,n,rhsWidth);
    mpfr_fma(backwardError.value,sourceNorm.value,solutionNorm.value,rhsNorm.value,rounding);
    if(!mpfr_zero_p(backwardError.value))
        mpfr_div(backwardError.value,residual.value,backwardError.value,rounding);
    mpMatrixNorm(inverseNorm.value,inverse,n,n);
    mpfr_mul(condition.value,scale.value,inverseNorm.value,rounding);
    mpfr_mul(amplification.value,condition.value,roundoff.value,rounding);
    mpfr_ui_div(reciprocalCondition.value,1,condition.value,rounding);
    mpfr_mul_ui(backwardThreshold.value,roundoff.value,64*n,rounding);
    const bool wellConditioned=lu.numericalRank==n&&mpfr_cmp_ui_2exp(amplification.value,1,-8)<0&&
        mpfr_cmp_ui_2exp(inverseDefect.value,1,-4)<0;
    const bool wellResolved=wellConditioned&&mpfr_cmp(backwardError.value,backwardThreshold.value)<=0;
    result["outcome"]=wellResolved?"solved":wellConditioned?"residual_not_resolved":"ill_conditioned_at_working_precision";
    result["evidence"]=wellResolved?"numerical_convergence":"unchecked";
    result["verification"]=result["evidence"];
    result["coverage"]=wellResolved?"complete_for_declared_scope":"candidate_only";
    result["condition_estimate_inf"]=pointSource(condition.value);
    result["reciprocal_condition_estimate_inf"]=pointSource(reciprocalCondition.value);
    result["estimated_roundoff_amplification"]=pointSource(amplification.value);
    result["inverse_residual_inf"]=pointSource(inverseDefect.value);
    result["working_residual_inf"]=pointSource(residualWorking.value);
    result["input_residual_inf"]=pointSource(residual.value);
    result["estimated_relative_backward_error"]=pointSource(backwardError.value);
    result["condition_estimate_reliable"]=wellConditioned;
    result["rows"]=n;
    result["columns"]=rhsWidth;
    for(const auto& value:solution)result["entries"].push_back(pointSource(value.value));
    result["text"]=std::string(wellResolved?"MPFR numerical solve":
        wellConditioned?"MPFR solve did not resolve the input residual":"MPFR solve is ill-conditioned at working precision")+
        ". Estimated infinity-norm condition number "+mpLinearShort(condition.value)+
        " and input residual norm "+mpLinearShort(residual.value)+".";
    return result;
#else
    (void)coefficients;
    (void)rhs;
    (void)digits;
    throw Error(4,"Multiple-precision linear solves require the optional MPFR backend.");
#endif
}
