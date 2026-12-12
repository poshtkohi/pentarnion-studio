Json orderedMultiplicationSolve(ScalarContext& context,const Table& table,const Json& request,bool fixedLeft) {
    using namespace quadratic_field;
    const auto n=table.dimension();
    if(n>16)throw Error(7,"Exact ordered multiplication solves support dimension up to 16.");
    if(context.complex()||context.approximate()||!context.conditions().empty())
        throw Error(1,"Ordered multiplication requires unconditional exact real rational coordinates.");
    Field rational(context);
    const auto fromExpr=[&](const Expr& value) {
        const auto graph=expressionGraph(context,value);
        if(graph.at("kind")!="rational")
            throw Error(1,"Ordered multiplication requires exact rational coordinates without free variables.");
        return Number{rationalFromGraph(graph),0};
    };
    const auto readVector=[&](const Json& input) {
        if(!input.is_array()||input.size()!=n)
            throw Error(1,"An ordered multiplication solve needs a multiplier and right-hand side of the algebra dimension.");
        Vector result;
        result.reserve(n);
        for(const auto& entry:input) {
            const auto value=entry.is_string()?context.parse(entry.get_ref<const std::string&>()):readRational(context,entry);
            result.push_back(context.rational(fromExpr(value).scalar.str()));
        }
        if(context.approximate()||!context.conditions().empty())
            throw Error(1,"Ordered multiplication requires unconditional exact rational coordinates.");
        return result;
    };
    const auto multiplier=readVector(request.at("point"));
    const auto target=readVector(request.at("rhs"));
    const auto product=[&](const Vector& x){
        return fixedLeft?table.multiply(multiplier,x):table.multiply(x,multiplier);
    };
    ExactMatrix matrix(n,n),rhs(n,1);
    for(std::size_t col=0;col<n;++col) {
        const auto image=product(basisVector(context,n,col));
        for(std::size_t row=0;row<n;++row)matrix(row,col)=fromExpr(image[row]);
        rhs(col,0)=fromExpr(target[col]);
    }
    const auto rowReduction=exactReduce(rational,matrix);
    checkReduction(rational,matrix,rowReduction);
    const auto solution=exactSolve(rational,matrix,rowReduction,std::optional<ExactMatrix>(rhs));
    const auto kernel=exactRightKernel(rational,rowReduction);
    const auto column=[&](const ExactMatrix& input,std::size_t index) {
        Vector result;
        result.reserve(n);
        for(std::size_t row=0;row<n;++row)result.push_back(context.rational(input(row,index).scalar.str()));
        return result;
    };
    const Vector zero(n,context.integer(0));
    for(std::size_t k=0;k<kernel.columns;++k)verifyEquation(context,product(column(kernel,k)),zero);

    Json result=exactMatrixRepresentation(context,rational,solution.particular);
    result.update(Json{{"execution","completed"},{"representation","exact_ordered_multiplication_solve"},
        {"coverage","complete_for_declared_scope"},{"evidence","exact_identity_checked"},
        {"verification","exact_ordered_product_checked"},{"coefficient_domain","rational"},
        {"algebra_id",request.at("algebra_id")},{"side",fixedLeft?"left":"right"},
        {"solve_kind",solution.kind},{"rank",rowReduction.pivots.size()},{"nullity",kernel.columns},
        {"has_solution",solution.particular.columns==1?1:0},
        {"operator_matrix",exactMatrixRepresentation(context,rational,matrix)},
        {"nullspace",exactMatrixRepresentation(context,rational,kernel)},
        {"left_witness",exactMatrixRepresentation(context,rational,solution.witness)}});
    if(solution.particular.columns==1) {
        verifyEquation(context,product(column(solution.particular,0)),target);
        result["text"]=solution.kind=="unique"?"The ordered multiplication equation has one exact solution.":
            "The ordered multiplication equation has an exact affine solution family.";
    } else {
        const auto pair=[&](const Vector& value) {
            auto sum=context.integer(0);
            for(std::size_t i=0;i<n;++i)
                sum=context.add(sum,context.mul(context.rational(solution.witness(0,i).scalar.str()),value[i]));
            return sum;
        };
        for(std::size_t i=0;i<n;++i)
            if(!context.isZero(pair(product(basisVector(context,n,i)))))
                throw Error(4,"The ordered-product incompatibility witness does not annihilate the image.");
        const auto pairing=pair(target);
        if(context.isZero(pairing)||!context.equal(pairing,context.rational(solution.witnessResidual.scalar.str())))
            throw Error(4,"The ordered-product incompatibility witness failed its target pairing.");
        result["witness_pairing"]=solution.witnessResidual.scalar.str();
        result["text"]="The exact covector annihilates every ordered product but pairs nontrivially with the target.";
    }
    return result;
}
