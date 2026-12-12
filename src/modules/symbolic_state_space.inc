namespace matrix_equations {

inline ExactReduction certifiedReduction(Field& field,const ExactMatrix& matrix) {
    auto reduction=exactReduce(field,matrix);
    checkReduction(field,matrix,reduction);
    return reduction;
}

inline ExactMatrix checkedGramian(ScalarContext& context,Field& field,const ExactMatrix& dynamics,
                                  const ExactMatrix& weight,std::size_t rank) {
    const auto n=dynamics.rows;
    const auto adjoint=transpose(dynamics);
    auto target=weight;
    for(auto& entry:target.entries)entry=field.negate(entry);
    const auto sources=[&](const ExactMatrix& matrix) {
        return exactMatrixRepresentation(context,field,matrix).at("entries");
    };
    const auto report=exactSylvester(context,{{"matrix_rows",n},{"matrix_columns",n},{"right_order",n},
        {"entries",sources(dynamics)},{"right",sources(adjoint)},{"target",sources(target)}});
    if(report.at("solution_kind")!="unique")
        throw Error(4,"The Lyapunov equation of a Hurwitz system did not have a unique Gramian.");
    auto gramian=exactRationalSquare(context,report.at("entries"),n);
    if(gramian!=transpose(gramian)||sylvesterImage(field,dynamics,adjoint,gramian)!=target||
       certifiedReduction(field,gramian).pivots.size()!=rank)
        throw Error(4,"The stable Gramian failed symmetry, the exact equation, or the structural rank check.");
    return gramian;
}

inline void exactFrequencyResponse(ScalarContext& context,Field& field,const ExactMatrix& a,
    const ExactMatrix& b,const ExactMatrix& c,const ExactMatrix& d,const Rational& omega,Json& report) {
    const auto n=a.rows,m=b.columns;
    ExactMatrix resolvent(2*n,2*n);
    for(std::size_t i=0;i<n;++i) {
        for(std::size_t j=0;j<n;++j) {
            const auto entry=field.negate(a(i,j));
            resolvent(i,j)=entry;
            resolvent(n+i,n+j)=entry;
        }
        resolvent(i,n+i)=Number{-omega,0};
        resolvent(n+i,i)=Number{omega,0};
    }
    const auto reduction=certifiedReduction(field,resolvent);
    report["angular_frequency"]=omega.str();
    if(reduction.pivots.size()!=2*n) {
        report["frequency_status"]="resolvent_singular";
        return;
    }

    ExactMatrix real(n,m),imaginary(n,m);
    for(std::size_t input=0;input<m;++input) {
        ExactMatrix rhs(2*n,1);
        for(std::size_t i=0;i<n;++i)rhs(i,0)=b(i,input);
        const auto solved=exactSolve(field,resolvent,reduction,std::optional<ExactMatrix>(rhs));
        if(solved.kind!="unique")throw Error(4,"The full-rank frequency response lost its unique resolvent column.");
        for(std::size_t i=0;i<n;++i) {
            real(i,input)=solved.particular(i,0);
            imaginary(i,input)=solved.particular(n+i,0);
        }
    }
    // Check the original complex-state equations using their two real identities.
    auto checkReal=exactProduct(field,a,real);
    auto checkImaginary=exactProduct(field,a,imaginary);
    for(std::size_t i=0;i<real.entries.size();++i) {
        checkReal.entries[i]=field.add(checkReal.entries[i],field.multiply(Number{omega,0},imaginary.entries[i]));
        checkImaginary.entries[i]=field.add(checkImaginary.entries[i],field.multiply(Number{-omega,0},real.entries[i]));
        if(checkReal.entries[i]!=field.negate(b.entries[i])||checkImaginary.entries[i]!=Number{})
            throw Error(4,"The frequency response failed direct substitution in the complex resolvent.");
    }
    auto realOutput=exactProduct(field,c,real);
    accumulate(field,realOutput,d);
    report["frequency_real"]=exactMatrixRepresentation(context,field,realOutput);
    report["frequency_imaginary"]=exactMatrixRepresentation(context,field,exactProduct(field,c,imaginary));
    report["frequency_status"]="verified_frequency_response";
}

inline Json exactStateSpace(ScalarContext& context,const Json& request) {
    const auto n=request.at("matrix_rows").get<std::size_t>();
    const auto m=request.at("input_count").get<std::size_t>();
    const auto p=request.at("output_count").get<std::size_t>();
    if(n<1||n>4||m<1||m>4||p<1||p>4||request.at("matrix_columns").get<std::size_t>()!=n||
       context.complex()||context.approximate())
        throw Error(1,"Exact state-space diagnostics require 1..4 real states, inputs and outputs.");
    Field field(context);
    const auto a=exactRationalSquare(context,request.at("entries"),n);
    const auto b=readClosedRationalMatrix(context,request.at("input_matrix"),n,m);
    const auto c=readClosedRationalMatrix(context,request.at("output_matrix"),p,n);
    const auto d=request.contains("feedthrough")?
        readClosedRationalMatrix(context,request.at("feedthrough"),p,m):ExactMatrix(p,m);
    std::optional<Rational> omega;
    if(request.contains("frequency")) {
        omega=rationalFromGraph(expressionGraph(context,parseExact(context,request.at("frequency"))));
        checkCoefficient(*omega);
    }
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"State-space analysis requires unconditional exact rational matrices and frequency.");

    ExactMatrix controllability(n,n*m),observability(n*p,n);
    auto bPower=b,cPower=c;
    for(std::size_t power=0;power<n;++power) {
        for(std::size_t i=0;i<n;++i)
            for(std::size_t j=0;j<m;++j)
                controllability(i,power*m+j)=bPower(i,j);
        for(std::size_t i=0;i<p;++i)
            for(std::size_t j=0;j<n;++j)
                observability(power*p+i,j)=cPower(i,j);
        if(power+1<n) {
            bPower=exactProduct(field,a,bPower);
            cPower=exactProduct(field,cPower,a);
        }
    }
    const auto controlRank=certifiedReduction(field,controllability).pivots.size();
    const auto observeRank=certifiedReduction(field,observability).pivots.size();
    Json report={{"execution","completed"},{"representation","exact_continuous_state_space"},
        {"coverage","supplied_rational_continuous_state_space"},{"verification","algebraic_certificate_verified"},
        {"evidence","exact_structural_rank_and_lyapunov_checked"},{"state_count",n},{"input_count",m},
        {"output_count",p},{"controllability_rank",controlRank},{"observability_rank",observeRank},
        {"minimal",controlRank==n&&observeRank==n?1:0},
        {"gramian_status","requires_hurwitz"},{"frequency_status","not_requested"},
        {"state_matrix",exactMatrixRepresentation(context,field,a)},
        {"input_matrix",exactMatrixRepresentation(context,field,b)},
        {"output_matrix",exactMatrixRepresentation(context,field,c)},
        {"feedthrough",exactMatrixRepresentation(context,field,d)},
        {"observability_matrix",exactMatrixRepresentation(context,field,observability)}};
    report.update(exactMatrixRepresentation(context,field,controllability));
    auto stability=exactLinearLyapunov(context,request);
    report["stability"]=stability.at("outcome");
    if(stability.at("outcome")=="hurwitz_certified") {
        const auto reach=checkedGramian(context,field,a,exactProduct(field,b,transpose(b)),controlRank);
        const auto observe=checkedGramian(context,field,transpose(a),exactProduct(field,transpose(c),c),observeRank);
        report["controllability_gramian"]=exactMatrixRepresentation(context,field,reach);
        report["observability_gramian"]=exactMatrixRepresentation(context,field,observe);
        report["stability_metric"]=std::move(stability);
        report["gramian_status"]="verified_infinite_horizon";
    }
    if(omega)exactFrequencyResponse(context,field,a,b,c,d,*omega,report);
    return report;
}

}
