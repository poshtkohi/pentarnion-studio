namespace matrix_equations {

struct QpCertificate {
    ExactMatrix x,multipliers,slacks,stationarity;
    Number objective;
    std::vector<std::size_t> workingSet,tight;

    QpCertificate(std::size_t n,std::size_t m)
        :x(n,1),multipliers(m,1),slacks(m,1),stationarity(n,1) {}
};

inline std::optional<QpCertificate> checkQpWorkingSet(Field& field,const ExactMatrix& q,const ExactMatrix& c,
    const ExactMatrix& g,const ExactMatrix& h,const std::vector<std::size_t>& active) {
    const auto n=q.rows,m=g.rows,width=n+active.size();
    ExactMatrix system(width,width),rhs(width,1);
    for(std::size_t i=0;i<n;++i) {
        rhs(i,0)=field.negate(c(i,0));
        for(std::size_t j=0;j<n;++j)system(i,j)=q(i,j);
        for(std::size_t j=0;j<active.size();++j)
            system(i,n+j)=system(n+j,i)=g(active[j],i);
    }
    for(std::size_t j=0;j<active.size();++j)rhs(n+j,0)=h(active[j],0);
    const auto reduction=exactReduce(field,system);
    checkReduction(field,system,reduction);
    if(reduction.pivots.size()!=width)return {};
    const auto solved=exactSolve(field,system,reduction,std::optional<ExactMatrix>(rhs));
    if(solved.kind!="unique")
        throw Error(4,"The full-rank working set unexpectedly lost its unique exact solve.");

    QpCertificate result(n,m);
    for(std::size_t i=0;i<n;++i)result.x(i,0)=solved.particular(i,0);
    for(std::size_t i=0;i<active.size();++i)
        result.multipliers(active[i],0)=solved.particular(n+i,0);
    const auto gx=exactProduct(field,g,result.x);
    result.slacks=h;
    accumulate(field,result.slacks,gx,true);
    for(std::size_t i=0;i<m;++i) {
        const auto slack=result.slacks(i,0),multiplier=result.multipliers(i,0);
        if(slack.scalar<0||multiplier.scalar<0)return {};
        if(field.multiply(slack,multiplier)!=Number{})
            throw Error(4,"The exact QP candidate failed complementarity.");
        if(slack==Number{})result.tight.push_back(i+1);
    }
    const auto qx=exactProduct(field,q,result.x);
    result.stationarity=qx;
    accumulate(field,result.stationarity,c);
    accumulate(field,result.stationarity,exactProduct(field,transpose(g),result.multipliers));
    if(result.stationarity!=ExactMatrix(n,1))
        throw Error(4,"The exact QP candidate failed direct stationarity verification.");
    for(std::size_t i=0;i<n;++i)
        result.objective=field.add(result.objective,
            field.multiply(result.x(i,0),field.add(c(i,0),field.multiply(Number{Rational(1)/2,0},qx(i,0)))));
    for(const auto index:active)result.workingSet.push_back(index+1);
    return result;
}

inline Json solveStrictConvexQp(ScalarContext& context,const Json& request) {
    const auto n=request.at("matrix_rows").get<std::size_t>();
    const auto m=request.value("inequality_count",std::size_t{0});
    const auto cap=request.value("max_candidates",std::size_t{163});
    if(n<1||n>4||m>8||cap<1||cap>163||request.at("matrix_columns").get<std::size_t>()!=n||
       context.approximate()||context.complex())
        throw Error(1,"Use exact rational data for 1..4 QP variables, up to 8 inequalities and a candidate cap in 1..163.");
    if(request.contains("inequalities")!=request.contains("bounds")||
       (m>0)!=request.contains("inequalities"))
        throw Error(1,"The inequality matrix and bound column must be supplied together.");
    Field field(context);
    const auto q=exactRationalSquare(context,request.at("entries"),n);
    const auto c=readClosedRationalMatrix(context,request.at("linear"),n,1);
    const auto g=m?readClosedRationalMatrix(context,request.at("inequalities"),m,n):ExactMatrix(0,n);
    const auto h=m?readClosedRationalMatrix(context,request.at("bounds"),m,1):ExactMatrix(0,1);
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"The exact QP needs unconditional rational coefficients.");
    if(!positiveRationalDefinite(field,q))
        throw Error(1,"The QP Hessian must be symmetric positive definite.");

    std::size_t tested=0;
    bool capped=false;
    std::vector<std::size_t> active;
    std::optional<QpCertificate> optimum;
    const auto search=[&](auto&& self,std::size_t start,std::size_t remaining)->bool {
        if(remaining==0) {
            context.tick();
            if(tested==cap){capped=true;return true;}
            ++tested;
            optimum=checkQpWorkingSet(field,q,c,g,h,active);
            return optimum.has_value();
        }
        for(std::size_t i=start;i+remaining<=m;++i) {
            active.push_back(i);
            const bool stop=self(self,i+1,remaining-1);
            active.pop_back();
            if(stop)return true;
        }
        return false;
    };
    for(std::size_t size=0;size<=std::min(n,m);++size)
        if(search(search,0,size))break;

    Json report={{"execution","completed"},{"representation","exact_strictly_convex_qp"},
        {"coverage","bounded_rational_active_set_enumeration"},{"verification","unchecked"},
        {"evidence","no_optimum_certificate"},{"outcome",capped?"candidate_limit":"no_kkt_witness"},
        {"tested_candidates",tested},{"variable_count",n},{"inequality_count",m},{"kkt_verified",0},
        {"search_complete",!optimum&&!capped?1:0},{"hessian_positive_definite",1}};
    if(!optimum)return report;
    report["outcome"]="unique_optimum";
    report["verification"]="algebraic_certificate_verified";
    report["evidence"]="exact_strict_convexity_and_kkt_checked";
    report["kkt_verified"]=1;
    report.update(exactMatrixRepresentation(context,field,optimum->x));
    report["multipliers"]=exactMatrixRepresentation(context,field,optimum->multipliers);
    report["slacks"]=exactMatrixRepresentation(context,field,optimum->slacks);
    report["stationarity_residual"]=exactMatrixRepresentation(context,field,optimum->stationarity);
    report["objective"]=field.source(optimum->objective);
    report["working_set"]=optimum->workingSet;
    report["tight_indices"]=optimum->tight;
    return report;
}
}
