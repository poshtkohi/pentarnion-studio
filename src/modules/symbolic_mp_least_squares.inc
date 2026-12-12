// Included after the MPFR pivoted Householder QR kernel.
#ifdef PENTA_HAVE_MPFR
namespace {

MpOdeVector mpBackSubstituteQr(ScalarContext& context,const MpQrFactors& factors,
                               const MpOdeVector& rhs,std::size_t rows,std::size_t columns,
                               std::size_t width,unsigned bits) {
    auto transformed=mpOdeVector(columns*width,bits);
    for(std::size_t j=0;j<columns;++j) {
        context.tick(rows*width*(1+bits/128));
        for(std::size_t k=0;k<width;++k)
            for(std::size_t i=0;i<rows;++i)
                mpfr_fma(transformed[j*width+k].value,factors.q[i*columns+j].value,
                         rhs[i*width+k].value,transformed[j*width+k].value,rounding);
    }
    auto solution=mpOdeVector(columns*width,bits);
    MpFloat product(bits);
    for(std::size_t i=columns;i--!=0;) {
        context.tick((columns-i)*width*(1+bits/128));
        for(std::size_t k=0;k<width;++k) {
            auto entry=transformed[i*width+k].value;
            for(std::size_t j=i+1;j<columns;++j) {
                mpfr_mul(product.value,factors.r[i*columns+j].value,transformed[j*width+k].value,rounding);
                mpfr_sub(entry,entry,product.value,rounding);
            }
            mpfr_div(entry,entry,factors.r[i*columns+i].value,rounding);
            validatePoint(entry);
            mpfr_set(solution[factors.permutation[i]*width+k].value,entry,rounding);
        }
    }
    return solution;
}

struct MpLeastSquaresDefects {
    explicit MpLeastSquaresDefects(unsigned bits):fit(bits),stationarity(bits),relativeStationarity(bits) {}
    MpFloat fit,stationarity,relativeStationarity;
};

MpLeastSquaresDefects mpCheckLeastSquares(ScalarContext& context,const MpOdeVector& a,
                                         const MpOdeVector& b,const MpOdeVector& x,std::size_t rows,
                                         std::size_t columns,std::size_t width,unsigned bits) {
    MpLeastSquaresDefects result(bits);
    auto residual=mpOdeVector(rows,bits);
    MpFloat absEntry(bits),columnNorm(bits),aNorm(bits),atNorm(bits),xNorm(bits),bNorm(bits),
        defect(bits),scale(bits);
    mpMatrixNorm(aNorm.value,a,rows,columns);
    for(std::size_t j=0;j<columns;++j) {
        mpfr_set_zero(columnNorm.value,1);
        for(std::size_t i=0;i<rows;++i) {
            mpfr_abs(absEntry.value,a[i*columns+j].value,rounding);
            mpfr_add(columnNorm.value,columnNorm.value,absEntry.value,rounding);
        }
        mpfr_max(atNorm.value,atNorm.value,columnNorm.value,rounding);
    }
    for(std::size_t k=0;k<width;++k) {
        context.tick(2*rows*columns*(1+bits/128));
        mpfr_set_zero(bNorm.value,1);
        mpfr_set_zero(xNorm.value,1);
        for(std::size_t i=0;i<rows;++i) {
            auto entry=residual[i].value;
            mpfr_abs(absEntry.value,b[i*width+k].value,rounding);
            mpfr_max(bNorm.value,bNorm.value,absEntry.value,rounding);
            mpfr_neg(entry,b[i*width+k].value,rounding);
            for(std::size_t j=0;j<columns;++j)
                mpfr_fma(entry,a[i*columns+j].value,x[j*width+k].value,entry,rounding);
            mpfr_abs(absEntry.value,entry,rounding);
            mpfr_max(result.fit.value,result.fit.value,absEntry.value,rounding);
        }
        mpfr_set_zero(defect.value,1);
        for(std::size_t j=0;j<columns;++j) {
            mpfr_abs(absEntry.value,x[j*width+k].value,rounding);
            mpfr_max(xNorm.value,xNorm.value,absEntry.value,rounding);
            mpfr_set_zero(columnNorm.value,1);
            for(std::size_t i=0;i<rows;++i)
                mpfr_fma(columnNorm.value,a[i*columns+j].value,residual[i].value,columnNorm.value,rounding);
            mpfr_abs(absEntry.value,columnNorm.value,rounding);
            mpfr_max(defect.value,defect.value,absEntry.value,rounding);
        }
        mpfr_max(result.stationarity.value,result.stationarity.value,defect.value,rounding);
        mpfr_fma(scale.value,aNorm.value,xNorm.value,bNorm.value,rounding);
        mpfr_mul(scale.value,scale.value,atNorm.value,rounding);
        if(!mpfr_zero_p(scale.value))mpfr_div(defect.value,defect.value,scale.value,rounding);
        mpfr_max(result.relativeStationarity.value,result.relativeStationarity.value,defect.value,rounding);
    }
    validatePoint(result.fit.value);
    validatePoint(result.stationarity.value);
    validatePoint(result.relativeStationarity.value);
    return result;
}

} // namespace
#endif

nlohmann::json ScalarContext::solveMpLeastSquares(const Matrix& coefficients,const Matrix& rhs,unsigned digits) {
    if(complex())return solveMpComplexBlock(*this,coefficients,rhs,digits,true);
#ifdef PENTA_HAVE_MPFR
    using Json=nlohmann::json;
    const auto rows=coefficients.size();
    const auto columns=coefficients.empty()?0:coefficients.front().size();
    const auto width=rhs.empty()?0:rhs.front().size();
    if(rows<1||rows>16||columns<1||columns>rows||rhs.size()!=rows||width<1||width>16||
       std::ranges::any_of(coefficients,[columns](const auto& row){return row.size()!=columns;})||
       std::ranges::any_of(rhs,[width](const auto& row){return row.size()!=width;}))
        throw Error(1,"MPFR least squares needs real A with 1..16 rows, columns no greater than rows and 1..16 matching right-hand sides.");

    const auto bits=workingBits(digits),guardBits=bits+48;
    const auto prepare=[&](const Matrix& matrix) {
        std::vector<Expr> entries;
        for(const auto& row:matrix)entries.insert(entries.end(),row.begin(),row.end());
        if(std::ranges::any_of(entries,[&](const auto& entry){return !symbols(entry).empty();}))
            throw Error(1,"MPFR least squares requires closed real scalar expressions.");
        return entries;
    };
    const auto aEntries=prepare(coefficients),bEntries=prepare(rhs);
    const auto evaluate=[&](const auto& entries,unsigned precision) {
        auto input=mpOdeVector(entries.size(),precision);
        MpOdeTape(*this,precision,entries,{},{},conditions()).run({},input);
        return input;
    };
    auto a=evaluate(aEntries,bits);
    MpFloat rankThreshold(guardBits),qualityLimit(guardBits);
    mpQrThresholds(a,rows,columns,bits,rankThreshold.value,qualityLimit.value);
    MpQrFactors factors(std::move(a),rows,columns,bits);
    factors.factor(*this);
    const auto rank=mpQrRank(factors,columns,columns,rankThreshold.value);

    const auto sourceA=evaluate(aEntries,guardBits);
    const auto sourceB=evaluate(bEntries,guardBits);
    MpFloat factorResidual(guardBits),orthogonality(guardBits);
    const bool factorResolved=mpQrQuality(*this,factors,sourceA,rows,columns,qualityLimit.value,
                                          factorResidual.value,orthogonality.value);
    const auto pointSource=[&](mpfr_srcptr value){return source(storePoint(*this,value));};
    Json result={{"execution","completed"},{"representation","mpfr_least_squares"},
        {"evidence","unchecked"},{"verification","unchecked"},{"coverage","unresolved_cases_remain"},
        {"method","MPFR column-pivoted Householder QR least squares"},{"working_digits",digits},
        {"bit_precision",bits},{"diagnostic_bit_precision",guardBits},{"rounding","nearest_even"},
        {"estimated_numerical_rank",rank},{"numerical_rank_threshold",pointSource(rankThreshold.value)},
        {"quality_threshold",pointSource(qualityLimit.value)},{"relative_qr_residual_inf",pointSource(factorResidual.value)},
        {"orthogonality_defect_inf",pointSource(orthogonality.value)},
        {"conditions",Json::array()},{"permutation",Json::array()}};
    for(const auto column:factors.permutation)result["permutation"].push_back(column+1);
    auto guards=Json::array();
    for(const auto& guard:conditions())
        guards.push_back({{"relation",guard.relation},{"expression",source(guard.expression)}});
    result["provenance_conditions"]=std::move(guards);
    if(!factorResolved||rank!=columns) {
        result["outcome"]=factorResolved?"numerically_rank_deficient":"factorization_not_resolved";
        result["text"]=factorResolved?"Rank is deficient at the selected working precision.":
                                       "The independent QR checks did not resolve at the selected precision.";
        return result;
    }

    const auto solution=mpBackSubstituteQr(*this,factors,evaluate(bEntries,bits),rows,columns,width,bits);
    const auto defects=mpCheckLeastSquares(*this,sourceA,sourceB,solution,rows,columns,width,guardBits);
    result["fit_residual_inf"]=pointSource(defects.fit.value);
    result["stationarity_residual_inf"]=pointSource(defects.stationarity.value);
    result["relative_stationarity_inf"]=pointSource(defects.relativeStationarity.value);
    if(mpfr_greater_p(defects.relativeStationarity.value,qualityLimit.value)) {
        result["outcome"]="stationarity_not_resolved";
        result["text"]="The guard-precision stationarity check did not resolve at the selected working precision.";
        return result;
    }
    result["outcome"]="least_squares_solved";
    result["evidence"]="numerical_stationarity_checked";
    result["verification"]=result["evidence"];
    result["coverage"]="complete_for_declared_scope";
    result["rows"]=columns;
    result["columns"]=width;
    result["entries"]=Json::array();
    for(const auto& value:solution)result["entries"].push_back(pointSource(value.value));
    result["text"]="MPFR least squares with maximum fit residual "+mpLinearShort(defects.fit.value)+
        " and relative stationarity defect "+mpLinearShort(defects.relativeStationarity.value)+".";
    return result;
#else
    (void)coefficients;
    (void)rhs;
    (void)digits;
    throw Error(4,"Multiple-precision least squares requires the optional MPFR backend.");
#endif
}
