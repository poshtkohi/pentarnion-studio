namespace {
nlohmann::json solveMpComplexBlock(ScalarContext& context,const Matrix& coefficients,
                                  const Matrix& rhs,unsigned digits,bool leastSquares) {
#if defined(PENTA_HAVE_MPC) && defined(PENTA_HAVE_MPFR)
    using Json=nlohmann::json;
    const auto rows=coefficients.size();
    const auto columns=coefficients.empty()?0:coefficients.front().size();
    const auto width=rhs.empty()?0:rhs.front().size();
    if(!context.complex()||rows<1||rows>8||columns<1||columns>rows||
       (!leastSquares&&columns!=rows)||rhs.size()!=rows||width<1||width>16||
       std::ranges::any_of(coefficients,[columns](const auto& row){return row.size()!=columns;})||
       std::ranges::any_of(rhs,[width](const auto& row){return row.size()!=width;}))
        throw Error(1,leastSquares?
            "Complex least squares needs a tall or square coefficient matrix of 1..8 rows and a matching right hand side.":
            "Complex multiprecision solve needs an order 1..8 square matrix and a matching right hand side.");

    std::vector<Expr> entries;
    entries.reserve(rows*(columns+width));
    for(const auto& row:coefficients)entries.insert(entries.end(),row.begin(),row.end());
    for(const auto& row:rhs)entries.insert(entries.end(),row.begin(),row.end());
    std::vector<std::pair<Expr,Expr>> coordinates;
    coordinates.reserve(entries.size());
    const auto guardBits=workingBits(digits)+48;
    evaluateComplexPoint(context,entries,guardBits,{},MPFR_RNDN,&coordinates);

    // The real block preserves the least-squares objective and maps the
    // transposed real stationarity equation to its complex adjoint form.
    ScalarContext realContext(false,[&context](std::size_t work){context.tick(work);},true);
    Matrix block(2*rows,std::vector<Expr>(2*columns));
    Matrix right(2*rows,std::vector<Expr>(width));
    for(std::size_t row=0;row<rows;++row) {
        for(std::size_t column=0;column<columns;++column) {
            const auto& [real,imaginary]=coordinates[row*columns+column];
            block[row][column]=block[rows+row][columns+column]=real;
            block[row][columns+column]=realContext.neg(imaginary);
            block[rows+row][column]=imaginary;
        }
        for(std::size_t column=0;column<width;++column) {
            const auto& [real,imaginary]=coordinates[rows*columns+row*width+column];
            right[row][column]=real;
            right[rows+row][column]=imaginary;
        }
    }
    auto result=leastSquares?realContext.solveMpLeastSquares(block,right,digits):
                             realContext.solveMpLinear(block,right,digits);
    result["representation"]=leastSquares?"mpc_embedded_least_squares":"mpc_embedded_matrix";
    result["method"]=leastSquares?"MPC coordinates and MPFR pivoted Householder QR in a real block":
                                  "MPC coordinates and MPFR complete-pivot LU in a real block";
    result["diagnostic_norm"]="real_block_infinity_norm";
    if(leastSquares)
        result["input_matrix"]={{"rows",rows},{"columns",columns},{"rhs_columns",width}};
    else {
        result["input_matrix"]={{"rows",rows},{"rhs_columns",width}};
        result["nonzero_elimination_pivots"]=result.value("nonzero_elimination_pivots",std::size_t{0})/2;
    }
    result["embedded_real_numerical_rank"]=result["estimated_numerical_rank"];
    result["estimated_numerical_rank"]=result.value("estimated_numerical_rank",std::size_t{0})/2;
    for(const auto& guard:context.conditions())
        result["provenance_conditions"].push_back({{"relation",guard.relation},{"expression",context.source(guard.expression)}});
    if(const auto found=result.find("entries");found!=result.end()&&!found->empty()) {
        const auto blockEntries=found->get<std::vector<std::string>>();
        if(blockEntries.size()!=2*columns*width)
            throw Error(4,"Complex multiprecision solve received a malformed real block solution.");
        auto complexEntries=Json::array();
        const auto unit=context.parse("I");
        for(std::size_t i=0;i<columns*width;++i)
            complexEntries.push_back(context.source(combineComplexPoint(context,context.parse(blockEntries[i]),
                context.parse(blockEntries[columns*width+i]),unit)));
        result["rows"]=columns;
        result["entries"]=std::move(complexEntries);
    }
    if(!leastSquares)
        result["text"]="Complex multiprecision linear solve. Status: "+result.at("outcome").get<std::string>()+".";
    return result;
#else
    (void)context;
    (void)coefficients;
    (void)rhs;
    (void)digits;
    (void)leastSquares;
    throw Error(4,"Complex multiprecision solves require the optional GNU MPC and MPFR backends.");
#endif
}
}

nlohmann::json ScalarContext::solveMpComplexLinear(const Matrix& coefficients,const Matrix& rhs,unsigned digits) {
    return solveMpComplexBlock(*this,coefficients,rhs,digits,false);
}
