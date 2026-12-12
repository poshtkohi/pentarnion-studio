nlohmann::json ScalarContext::factorMpLu(const Matrix& coefficients,unsigned digits) {
#ifdef PENTA_HAVE_MPFR
    using Json=nlohmann::json;
    const auto n=coefficients.size();
    if(complex()||n<1||n>16||
       std::ranges::any_of(coefficients,[n](const auto& row){return row.size()!=n;}))
        throw Error(1,"MPFR LU requires a real square matrix of order 1 to 16.");
    const auto bits=workingBits(digits),guardBits=bits+48;
    std::vector<Expr> entries;
    entries.reserve(n*n);
    for(const auto& row:coefficients)entries.insert(entries.end(),row.begin(),row.end());
    if(std::ranges::any_of(entries,[&](const Expr& value){return !symbols(value).empty();}))
        throw Error(1,"MPFR LU matrix coefficients must be closed real scalars.");
    auto working=mpOdeVector(n*n,bits),sourceValues=mpOdeVector(n*n,guardBits);
    MpOdeTape workTape(*this,bits,entries,{},{},conditions());
    MpOdeTape sourceTape(*this,guardBits,entries,{},{},conditions());
    workTape.run({},working);
    sourceTape.run({},sourceValues);

    MpFloat scale(guardBits),roundoff(guardBits),rankThreshold(guardBits),qualityThreshold(guardBits);
    mpMatrixNorm(scale.value,working,n,n);
    mpLinearRankThreshold(rankThreshold.value,roundoff.value,scale.value,bits,n);
    mpfr_mul_ui(qualityThreshold.value,roundoff.value,64*n,rounding);
    MpLinearFactors lu(n,bits);
    copyMpOdeVector(lu.values,working);
    lu.factor(*this,rankThreshold.value);

    auto lower=mpOdeVector(n*n,bits),upper=mpOdeVector(n*n,bits);
    auto permutedWorking=mpOdeVector(n*n,guardBits),permutedSource=mpOdeVector(n*n,guardBits);
    for(std::size_t i=0;i<n;++i) {
        mpfr_set_ui(lower[i*n+i].value,1,rounding);
        for(std::size_t j=0;j<n;++j) {
            const auto slot=i*n+j,index=lu.rowOrder[i]*n+lu.columnOrder[j];
            mpfr_set(permutedWorking[slot].value,working[index].value,rounding);
            mpfr_set(permutedSource[slot].value,sourceValues[index].value,rounding);
            if(i<=j)mpfr_set(upper[slot].value,lu.values[slot].value,rounding);
            else if(j<lu.nonzeroPivots)mpfr_set(lower[slot].value,lu.values[slot].value,rounding);
        }
    }
    MpFloat sourceResidual(guardBits),workingResidual(guardBits),sourceNorm(guardBits),relativeResidual(guardBits);
    mpLinearDefect(*this,sourceResidual.value,lower,upper,permutedSource,n,n);
    mpLinearDefect(*this,workingResidual.value,lower,upper,permutedWorking,n,n);
    mpMatrixNorm(sourceNorm.value,permutedSource,n,n);
    if(!mpfr_zero_p(sourceNorm.value))mpfr_div(relativeResidual.value,sourceResidual.value,sourceNorm.value,rounding);
    else mpfr_set(relativeResidual.value,sourceResidual.value,rounding);
    validatePoint(relativeResidual.value);
    const bool valid=mpfr_cmp(relativeResidual.value,qualityThreshold.value)<=0;
    const auto outcome=!valid?"residual_not_resolved":lu.nonzeroPivots<n?"singular_at_working_precision":
                       lu.numericalRank<n?"rank_deficient_at_working_precision":"factorized";

    const auto point=[&](mpfr_srcptr value){return source(storePoint(*this,value));};
    const auto matrixEntries=[&](const MpOdeVector& values){
        auto result=Json::array();
        for(const auto& value:values)result.push_back(point(value.value));
        return result;
    };
    auto rows=Json::array(),columns=Json::array();
    for(const auto index:lu.rowOrder)rows.push_back(index+1);
    for(const auto index:lu.columnOrder)columns.push_back(index+1);
    return {{"execution",valid?"completed":"partial"},{"representation","mpfr_matrix"},
        {"evidence","numerical_residual_recomputed"},{"verification",valid?"guard_precision_residual_test_passed":"residual_tolerance_unmet"},
        {"coverage",valid?"complete_for_declared_scope":"candidate_only"},{"outcome",outcome},
        {"method","MPFR complete-pivot LU"},{"rounding","nearest_even"},{"working_digits",digits},
        {"bit_precision",bits},{"diagnostic_bit_precision",guardBits},{"factors_valid",valid?1:0},
        {"estimated_numerical_rank",lu.numericalRank},{"nonzero_elimination_pivots",lu.nonzeroPivots},
        {"numerical_rank_threshold",point(rankThreshold.value)},{"quality_threshold",point(qualityThreshold.value)},
        {"input_residual_inf",point(sourceResidual.value)},{"working_residual_inf",point(workingResidual.value)},
        {"relative_residual_inf",point(relativeResidual.value)},{"input_norm_inf",point(sourceNorm.value)},
        {"row_permutation",std::move(rows)},{"column_permutation",std::move(columns)},
        {"rows",n},{"columns",n},{"entries",matrixEntries(lower)},
        {"u",{{"rows",n},{"columns",n},{"entries",matrixEntries(upper)}}},{"conditions",Json::array()}};
#else
    (void)coefficients;(void)digits;
    throw Error(4,"Multiple-precision LU requires the optional MPFR backend.");
#endif
}
