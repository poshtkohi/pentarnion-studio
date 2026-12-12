// Included after the real MPFR dense matrix helpers.
#ifdef PENTA_HAVE_MPFR
namespace {

MpOdeVector mpExpProduct(ScalarContext& context,const MpOdeVector& a,const MpOdeVector& b,
                        std::size_t order,unsigned bits) {
    auto result=mpOdeVector(order*order,bits);
    for(std::size_t i=0;i<order;++i) {
        context.tick(order);
        std::size_t scanned=0,products=0;
        for(std::size_t k=0;k<order;++k) {
            const auto left=a[i*order+k].value;
            if(mpfr_zero_p(left))continue;
            scanned+=order;
            for(std::size_t j=0;j<order;++j) {
                const auto right=b[k*order+j].value;
                if(mpfr_zero_p(right))continue;
                auto out=result[i*order+j].value;
                mpfr_fma(out,left,right,out,rounding);
                ++products;
            }
        }
        context.tick(scanned+products*(1+bits/128));
        for(std::size_t j=0;j<order;++j)validatePoint(result[i*order+j].value);
    }
    return result;
}

struct MpExponential {
    MpOdeVector value;
    unsigned degree;
};

MpExponential expAt(ScalarContext& context,const std::vector<Expr>& entries,
                     std::size_t order,unsigned bits,unsigned squarings) {
    auto scaled=mpOdeVector(order*order,bits);
    MpOdeTape(context,bits,entries,{},{},context.conditions()).run({},scaled);
    for(auto& entry:scaled)mpfr_div_2ui(entry.value,entry.value,squarings,rounding);
    MpFloat norm(bits),tail(bits),target(bits);
    mpMatrixNorm(norm.value,scaled,order,order);
    if(mpfr_cmp_d(norm.value,0.5)>0)
        throw Error(4,"Matrix exponential scaling failed its working norm check.");
    auto sum=mpOdeVector(order*order,bits),term=mpOdeVector(order*order,bits);
    for(std::size_t i=0;i<order;++i) {
        mpfr_set_ui(sum[i*order+i].value,1,rounding);
        mpfr_set_ui(term[i*order+i].value,1,rounding);
    }
    if(mpfr_zero_p(norm.value))return {std::move(sum),0};

    // For ||B|| <= 1/2, successive terms of (1/2)^k/k! shrink by
    // at least half. The omitted tail is at most twice its first term.
    mpfr_set_ui(tail.value,1,MPFR_RNDU);
    mpfr_set_ui_2exp(target.value,1,-static_cast<long>(bits)-2,MPFR_RNDU);
    unsigned degree=0;
    do {
        ++degree;
        mpfr_div_2ui(tail.value,tail.value,1,MPFR_RNDU);
        mpfr_div_ui(tail.value,tail.value,degree,MPFR_RNDU);
        if(mpfr_lessequal_p(tail.value,target.value))break;
        if(degree>1024)throw Error(7,"Matrix exponential Taylor degree exceeded its limit.");
        term=mpExpProduct(context,term,scaled,order,bits);
        // A zero matrix term has no further contribution at this precision.
        if(std::ranges::all_of(term,[](const auto& entry){return mpfr_zero_p(entry.value);}))break;
        for(std::size_t i=0;i<term.size();++i) {
            mpfr_div_ui(term[i].value,term[i].value,degree,rounding);
            mpfr_add(sum[i].value,sum[i].value,term[i].value,rounding);
        }
    } while(true);

    for(unsigned i=0;i<squarings;++i)sum=mpExpProduct(context,sum,sum,order,bits);
    return {std::move(sum),degree-1};
}

} // namespace
#endif

nlohmann::json ScalarContext::expMpMatrix(const Matrix& matrix,unsigned digits,bool entireFunctionBlock) {
#ifdef PENTA_HAVE_MPFR
    using Json=nlohmann::json;
    const auto n=matrix.size();
    if(complex()||n==0||n>(entireFunctionBlock?mp_entire::realBlockLimit:8u)||std::any_of(matrix.begin(),matrix.end(),[n](const auto& row){return row.size()!=n;})||
       digits>250)
        throw Error(1,entireFunctionBlock?"The matrix-function exponential block needs 1..16 real rows and 2 to 250 digits.":
            "MPFR matrix exponential needs a real square matrix of order 1..8 and 2 to 250 working digits.");
    const auto outputBits=workingBits(digits);
    std::vector<Expr> entries;
    for(const auto& row:matrix)
        for(const auto& entry:row) {
            if(!symbols(entry).empty())throw Error(1,"MPFR matrix exponential requires closed real entries.");
            entries.push_back(entry);
        }

    const auto probeBits=outputBits+32;
    auto probe=mpOdeVector(n*n,probeBits);
    MpOdeTape(*this,probeBits,entries,{},{},conditions()).run({},probe);
    MpFloat norm(probeBits);
    mpMatrixNorm(norm.value,probe,n,n);
    const auto squarings=mpfr_zero_p(norm.value)?0L:std::max(0L,mpfr_get_exp(norm.value)+2L);
    if(squarings>128)
        throw Error(7,"MPFR matrix exponential exceeds 128 allowed scaling steps.");
    const auto working=outputBits+48+static_cast<unsigned>(squarings);
    const auto initial=expAt(*this,entries,n,working,static_cast<unsigned>(squarings));
    const auto checkBits=working+40;
    const auto refined=expAt(*this,entries,n,checkBits,static_cast<unsigned>(squarings));
    auto output=mpOdeVector(n*n,outputBits),difference=mpOdeVector(n*n,checkBits);
    for(std::size_t i=0;i<n*n;++i) {
        mpfr_set(output[i].value,refined.value[i].value,rounding);
        mpfr_sub(difference[i].value,initial.value[i].value,refined.value[i].value,rounding);
    }
    MpFloat referenceNorm(checkBits),defect(checkBits),limit(checkBits);
    mpMatrixNorm(referenceNorm.value,refined.value,n,n);
    mpMatrixNorm(defect.value,difference,n,n);
    if(mpfr_zero_p(referenceNorm.value))
        throw Error(7,"Matrix exponential vanished at the working precision.");
    mpfr_div(defect.value,defect.value,referenceNorm.value,rounding);
    mpfr_set_ui_2exp(limit.value,static_cast<unsigned long>(16*n),1-static_cast<long>(outputBits),rounding);
    const bool converged=mpfr_lessequal_p(defect.value,limit.value);
    const auto* evidence=converged?"numerical_refinement_checked":"unchecked";
    const auto pointSource=[&](mpfr_srcptr value){return source(storePoint(*this,value));};
    Json report={{"execution","completed"},{"representation","mpfr_matrix_exponential"},
        {"outcome",converged?"evaluated":"refinement_not_resolved"},{"evidence",evidence},{"verification",evidence},
        {"coverage",converged?"complete_for_declared_scope":"candidate_only"},
        {"method","MPFR scaling-and-squaring Taylor matrix exponential"},{"working_digits",digits},
        {"squarings",squarings},{"taylor_terms",refined.degree+1},{"bit_precision",outputBits},
        {"refinement_bit_precision",checkBits},{"rounding","nearest_even"},
        {"relative_refinement_defect",pointSource(defect.value)},{"conditions",Json::array()},
        {"rows",n},{"columns",n},{"entries",Json::array()}};
    for(const auto& entry:output)report["entries"].push_back(pointSource(entry.value));
    auto guards=Json::array();
    for(const auto& guard:conditions())
        guards.push_back({{"relation",guard.relation},{"expression",source(guard.expression)}});
    report["provenance_conditions"]=std::move(guards);
    report["text"]="MPFR matrix exponential. Relative refinement defect "+mpLinearShort(defect.value)+".";
    return report;
#else
    (void)matrix;
    (void)digits;
    (void)entireFunctionBlock;
    throw Error(4,"Multiple-precision matrix exponential requires the optional MPFR backend.");
#endif
}

nlohmann::json mp_entire::complexExponentialBlock(ScalarContext& context,const Matrix& matrix,unsigned digits) {
#if defined(PENTA_HAVE_MPFR) && defined(PENTA_HAVE_MPC)
    const auto order=matrix.size();
    if(!context.complex()||!order||order>realBlockLimit/2)
        throw Error(1,"The complex exponential block exceeds its declared matrix-order limit.");
    std::vector<Expr> input;
    for(const auto& row:matrix)for(const auto& entry:row) {
        if(!context.symbols(entry).empty())
            throw Error(1,"The complex matrix function requires closed entries and directions.");
        input.push_back(entry);
    }
    std::vector<std::pair<Expr,Expr>> coordinates;
    evaluateComplexPoint(context,input,workingBits(digits)+24,{},MPFR_RNDN,&coordinates);
    ScalarContext real(false,[&](std::size_t units){context.tick(units);});
    Matrix block(2*order,std::vector<Expr>(2*order));
    for(std::size_t i=0;i<order;++i)for(std::size_t j=0;j<order;++j) {
        const auto& [a,b]=coordinates[i*order+j];
        const auto re=real.parse(context.source(a)),im=real.parse(context.source(b));
        block[i][j]=block[i+order][j+order]=re;
        block[i+order][j]=im;
        block[i][j+order]=real.neg(im);
    }
    auto report=real.expMpMatrix(block,digits,true);
    auto realEntries=std::move(report.at("entries"));
    report["entries"]=nlohmann::json::array();
    const auto imaginary=context.parse("I");
    for(std::size_t i=0;i<order;++i)for(std::size_t j=0;j<order;++j) {
        const auto index=i*2*order+j;
        auto re=context.parse(realEntries.at(index).get_ref<const std::string&>());
        auto im=context.parse(realEntries.at(index+2*order*order).get_ref<const std::string&>());
        report["entries"].push_back(context.source(combineComplexPoint(context,std::move(re),im,imaginary)));
    }
    report["rows"]=report["columns"]=order;
    return report;
#else
    (void)context;(void)matrix;(void)digits;
    throw Error(4,"Complex multiprecision matrix functions require the optional MPFR and MPC backends.");
#endif
}

nlohmann::json ScalarContext::expMpComplexMatrix(const Matrix& matrix,unsigned digits,const Matrix& direction) {
    if(!complex())throw Error(1,"The complex exponential needs a matrix in the complex scalar context.");
    if(direction.empty())return entireMpMatrix(*this,matrix,digits,"exp");
    return entireMpMatrix(*this,matrix,digits,"frechet_exp",{direction});
}