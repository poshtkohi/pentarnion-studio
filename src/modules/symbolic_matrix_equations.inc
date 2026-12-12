namespace matrix_equations {

inline ExactMatrix transpose(const ExactMatrix& matrix) {
    ExactMatrix out(matrix.columns,matrix.rows);
    for(std::size_t i=0;i<matrix.rows;++i)
        for(std::size_t j=0;j<matrix.columns;++j)
            out(j,i)=matrix(i,j);
    return out;
}

inline void accumulate(Field& field,ExactMatrix& target,const ExactMatrix& other,bool subtract=false) {
    for(std::size_t i=0;i<target.entries.size();++i)
        target.entries[i]=field.add(target.entries[i],subtract?field.negate(other.entries[i]):other.entries[i]);
}

inline ExactMatrix sylvesterImage(Field& field,const ExactMatrix& a,const ExactMatrix& b,const ExactMatrix& x) {
    auto image=exactProduct(field,a,x);
    accumulate(field,image,exactProduct(field,x,b));
    return image;
}

inline Json exactSylvester(ScalarContext& context,const Json& request) {
    const auto n=request.at("matrix_rows").get<std::size_t>();
    const auto m=request.at("right_order").get<std::size_t>();
    if(n<1||n>4||m<1||m>4||request.at("matrix_columns").get<std::size_t>()!=n||
       context.complex()||context.approximate())
        throw Error(1,"Sylvester solving requires exact rational square coefficient matrices of order 1..4.");
    Field field(context);
    const auto a=exactRationalSquare(context,request.at("entries"),n);
    const auto b=exactRationalSquare(context,request.at("right"),m);
    const auto c=readClosedRationalMatrix(context,request.at("target"),n,m);
    if(!context.conditions().empty())
        throw Error(1,"Sylvester solving requires unconditional rational coefficients.");
    const auto width=n*m;
    ExactMatrix system(width,width),rhs(width,1);
    rhs.entries=c.entries;
    for(std::size_t i=0;i<n;++i)
        for(std::size_t j=0;j<m;++j) {
            const auto row=i*m+j;
            for(std::size_t k=0;k<n;++k)
                system(row,k*m+j)=a(i,k);
            for(std::size_t k=0;k<m;++k)
                system(row,i*m+k)=field.add(system(row,i*m+k),b(k,j));
        }
    const auto reduction=exactReduce(field,system);
    checkReduction(field,system,reduction);
    const auto solution=exactSolve(field,system,reduction,std::optional<ExactMatrix>(rhs));
    const auto rank=reduction.pivots.size();
    Json report={{"execution","completed"},{"representation","exact_rational_sylvester"},
        {"coverage","complete_for_declared_scope"},{"verification","algebraic_certificate_verified"},
        {"evidence","exact_matrix_residual_and_rank_checked"},{"solution_kind",solution.kind},
        {"operator_rank",rank},{"free_count",width-rank}};
    const ExactMatrix zero(n,m);
    if(solution.kind=="inconsistent") {
        ExactMatrix witness(n,m);
        witness.entries=solution.witness.entries;
        Number pairing{};
        for(std::size_t i=0;i<width;++i)
            pairing=field.add(pairing,field.multiply(witness.entries[i],c.entries[i]));
        if(sylvesterImage(field,transpose(a),transpose(b),witness)!=zero||
           pairing==Number{}||pairing!=solution.witnessResidual)
            throw Error(4,"The Sylvester incompatibility witness failed in matrix coordinates.");
        report["evidence"]="exact_matrix_incompatibility_witness_checked";
        report["inconsistency_witness"]=exactMatrixRepresentation(context,field,witness);
        report["witness_pairing"]=field.source(pairing);
        return report;
    }
    ExactMatrix x(n,m);
    x.entries=solution.particular.entries;
    if(sylvesterImage(field,a,b,x)!=c)
        throw Error(4,"The Sylvester particular solution failed direct matrix substitution.");
    const auto kernel=exactRightKernel(field,reduction);
    for(std::size_t column=0;column<kernel.columns;++column) {
        ExactMatrix direction(n,m);
        for(std::size_t i=0;i<width;++i)direction.entries[i]=kernel(i,column);
        if(sylvesterImage(field,a,b,direction)!=zero)
            throw Error(4,"A Sylvester free direction failed direct matrix substitution.");
    }
    report.update(exactMatrixRepresentation(context,field,x));
    report["directions"]=exactMatrixRepresentation(context,field,kernel);
    return report;
}

inline Json verifyContinuousRiccati(ScalarContext& context,const Json& request) {
    const auto n=request.at("matrix_rows").get<std::size_t>();
    const auto m=request.at("control_count").get<std::size_t>();
    if(n<1||n>4||m<1||m>4||request.at("matrix_columns").get<std::size_t>()!=n||
       context.complex()||context.approximate())
        throw Error(1,"The exact Riccati verifier requires 1..4 state and 1..4 control coordinates.");
    Field field(context);
    const auto a=exactRationalSquare(context,request.at("entries"),n);
    const auto b=readClosedRationalMatrix(context,request.at("control"),n,m);
    const auto q=exactRationalSquare(context,request.at("weight"),n);
    const auto r=exactRationalSquare(context,request.at("control_weight"),m);
    const auto p=exactRationalSquare(context,request.at("candidate"),n);
    if(!context.conditions().empty())
        throw Error(1,"The Riccati verifier requires unconditional rational entries.");
    if(q!=transpose(q)||p!=transpose(p)||!positiveRationalDefinite(field,r))
        throw Error(1,"Q and P must be symmetric and R must be symmetric positive definite.");
    const auto reduction=exactReduce(field,r);
    checkReduction(field,r,reduction);
    const auto btp=exactProduct(field,transpose(b),p);
    const auto gain=exactProduct(field,reduction.transform,btp);
    if(exactProduct(field,r,gain)!=btp)
        throw Error(4,"The Riccati feedback failed the exact gain equation.");
    const auto feedback=exactProduct(field,b,gain);
    auto loop=a;
    accumulate(field,loop,feedback,true);
    auto residual=sylvesterImage(field,transpose(a),a,p);
    accumulate(field,residual,exactProduct(field,p,feedback),true);
    accumulate(field,residual,q);
    const bool valid=residual==ExactMatrix(n,n);
    Json report={{"execution","completed"},{"representation","exact_continuous_riccati_witness"},
        {"coverage","supplied_rational_candidate"},{"verification","exact_residual_checked"},
        {"evidence","exact_riccati_residual_checked"},{"solution_verified",valid?1:0},
        {"stability","not_checked"},{"outcome","residual_nonzero"},
        {"gain",exactMatrixRepresentation(context,field,gain)},
        {"closed_loop",exactMatrixRepresentation(context,field,loop)}};
    report.update(exactMatrixRepresentation(context,field,residual));
    if(!valid)return report;
    const auto loopInput=report.at("closed_loop").at("entries");
    auto certificate=exactLinearLyapunov(context,{{"matrix_rows",n},{"matrix_columns",n},{"entries",loopInput}});
    const bool stabilizing=certificate.at("outcome")=="hurwitz_certified";
    report["verification"]="algebraic_certificate_verified";
    report["evidence"]="exact_riccati_residual_and_closed_loop_lyapunov_checked";
    report["stability"]=stabilizing?"hurwitz_certified":"not_hurwitz";
    report["outcome"]=stabilizing?"stabilizing_solution":"nonstabilizing_solution";
    if(stabilizing) report["lyapunov"]=std::move(certificate);
    return report;
}

}
