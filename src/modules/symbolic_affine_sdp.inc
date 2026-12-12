namespace matrix_equations {

struct PsdWitness {
    bool symmetric=false,positive=false;
    std::size_t checked=0;
    Json negativeMinor=Json::object();
};

inline PsdWitness verifyPositiveSemidefinite(ScalarContext& context,const ExactMatrix& matrix) {
    PsdWitness proof;
    proof.symmetric=matrix==transpose(matrix);
    if(!proof.symmetric)return proof;
    const auto end=std::size_t{1}<<matrix.rows;
    for(std::size_t mask=1;mask<end;++mask) {
        context.tick();
        std::vector<std::size_t> selection;
        for(std::size_t i=0;i<matrix.rows;++i)if(mask&(std::size_t{1}<<i)) {
            selection.push_back(i);
        }
        Matrix principal;
        for(const auto i:selection) {
            std::vector<Expr> row;
            for(const auto j:selection)row.push_back(context.rational(matrix(i,j).scalar.str()));
            principal.push_back(std::move(row));
        }
        const auto determinant=context.determinant(std::move(principal));
        const auto minor=rationalFromGraph(expressionGraph(context,determinant));
        checkCoefficient(minor);
        ++proof.checked;
        if(minor<0) {
            for(auto& index:selection)++index;
            proof.negativeMinor={{"indices",std::move(selection)},{"value",minor.str()}};
            return proof;
        }
    }
    proof.positive=true;
    return proof;
}

inline Number matrixPairing(Field& field,const ExactMatrix& left,const ExactMatrix& right) {
    Number value;
    for(std::size_t i=0;i<left.entries.size();++i)
        value=field.add(value,field.multiply(left.entries[i],right.entries[i]));
    return value;
}

inline Json verifyAffineSdp(ScalarContext& context,const Json& request) {
    const auto n=request.at("variable_count").get<std::size_t>();
    const auto m=request.at("matrix_columns").get<std::size_t>();
    if(n<1||n>4||m<1||m>4||request.at("matrix_rows").get<std::size_t>()!=(n+1)*m||
       context.approximate()||context.complex()||(!request.contains("primal")&&!request.contains("dual")))
        throw Error(1,"Supply a rational affine SDP of order 1..4 with 1..4 variables and at least one witness.");
    Field field(context);
    const auto c=readClosedRationalMatrix(context,request.at("objective"),n,1);
    const auto blocks=readClosedRationalMatrix(context,request.at("entries"),(n+1)*m,m);
    std::vector<ExactMatrix> coefficients;
    for(std::size_t k=0;k<=n;++k) {
        ExactMatrix block(m,m);
        for(std::size_t i=0;i<m;++i)
            for(std::size_t j=0;j<m;++j)
                block(i,j)=blocks(k*m+i,j);
        if(block!=transpose(block))
            throw Error(1,"Every SDP coefficient block must be symmetric.");
        coefficients.push_back(std::move(block));
    }

    Json report={{"execution","completed"},{"representation","exact_affine_sdp_certificate"},
        {"coverage","supplied_rational_witnesses"},{"verification","exact_identity_checked"},
        {"evidence","exact_primal_dual_equations_and_principal_minors_checked"},
        {"outcome","witness_rejected"},{"primal_status","not_supplied"},{"dual_status","not_supplied"},
        {"variable_count",n},{"matrix_order",m},{"primal_feasible",0},{"dual_feasible",0},
        {"primal_minors_checked",0},{"dual_minors_checked",0},{"complementary",0}};
    std::optional<ExactMatrix> primalSlack,dual;
    std::optional<Number> upper,lower;
    if(request.contains("primal")) {
        const auto x=readClosedRationalMatrix(context,request.at("primal"),n,1);
        primalSlack=coefficients.front();
        for(std::size_t k=0;k<n;++k)
            for(std::size_t cell=0;cell<m*m;++cell)
                primalSlack->entries[cell]=field.add(primalSlack->entries[cell],
                    field.multiply(x(k,0),coefficients[k+1].entries[cell]));
        const auto proof=verifyPositiveSemidefinite(context,*primalSlack);
        report["primal_minors_checked"]=proof.checked;
        report["primal_status"]=proof.positive?"feasible":"not_positive_semidefinite";
        report["primal_slack"]=exactMatrixRepresentation(context,field,*primalSlack);
        report.update(report.at("primal_slack"));
        if(proof.positive)upper=matrixPairing(field,c,x);
        else report["primal_negative_minor"]=proof.negativeMinor;
    }
    if(request.contains("dual")) {
        dual=readClosedRationalMatrix(context,request.at("dual"),m,m);
        const auto proof=verifyPositiveSemidefinite(context,*dual);
        report["dual_minors_checked"]=proof.checked;
        ExactMatrix residual(n,1);
        for(std::size_t i=0;i<n;++i)
            residual(i,0)=field.add(matrixPairing(field,coefficients[i+1],*dual),field.negate(c(i,0)));
        report["dual_residual"]=exactMatrixRepresentation(context,field,residual);
        report["dual_matrix"]=exactMatrixRepresentation(context,field,*dual);
        if(!primalSlack)report.update(report.at("dual_matrix"));
        if(!proof.symmetric)report["dual_status"]="not_symmetric";
        else if(!proof.positive) {
            report["dual_status"]="not_positive_semidefinite";
            report["dual_negative_minor"]=proof.negativeMinor;
        } else if(residual!=ExactMatrix(n,1))report["dual_status"]="affine_residual_nonzero";
        else {
            report["dual_status"]="feasible";
            lower=field.negate(matrixPairing(field,coefficients.front(),*dual));
        }
    }
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"Affine SDP witnesses require unconditional rational data.");
    if(upper) {
        report["upper_bound"]=field.source(*upper);
        report["primal_feasible"]=1;
        report["outcome"]="verified_primal_bound";
    }
    if(lower) {
        report["lower_bound"]=field.source(*lower);
        report["dual_feasible"]=1;
        report["outcome"]="verified_dual_bound";
    }
    if(upper||lower)report["verification"]="algebraic_certificate_verified";
    if(upper&&lower) {
        const auto gap=field.add(*upper,field.negate(*lower));
        if(gap.scalar<0||gap!=matrixPairing(field,*primalSlack,*dual))
            throw Error(4,"The exact affine SDP witnesses violate weak duality or its trace identity.");
        const auto product=exactProduct(field,*primalSlack,*dual);
        report["complementarity_product"]=exactMatrixRepresentation(context,field,product);
        report["duality_gap"]=field.source(gap);
        report["outcome"]="verified_bounds";
        if(gap==Number{}) {
            if(product!=ExactMatrix(m,m))
                throw Error(4,"The zero-gap PSD certificate failed exact matrix complementarity.");
            report["outcome"]="verified_optimum";
            report["complementary"]=1;
        }
    }
    return report;
}

}
