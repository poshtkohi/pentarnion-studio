inline ExactMatrix readClosedRationalMatrix(ScalarContext& context,const Json& entries,
                                            std::size_t rows,std::size_t columns) {
    if(!entries.is_array()||entries.size()!=rows*columns)
        throw Error(1,"Exact rational matrix dimensions do not match the entries.");
    ExactMatrix matrix(rows,columns);
    for(std::size_t i=0;i<entries.size();++i) {
        context.tick();
        matrix.entries[i].scalar=rationalFromGraph(expressionGraph(context,parseExact(context,entries[i])));
        checkCoefficient(matrix.entries[i].scalar);
    }
    return matrix;
}

inline ExactMatrix exactRationalSquare(ScalarContext& context,const Json& entries,std::size_t n) {
    return readClosedRationalMatrix(context,entries,n,n);
}

inline bool positiveRationalDefinite(Field& field,ExactMatrix matrix) {
    for(std::size_t i=0;i<matrix.rows;++i)
        for(std::size_t j=i+1;j<matrix.columns;++j)
            if(matrix(i,j)!=matrix(j,i))return false;
    for(std::size_t pivot=0;pivot<matrix.rows;++pivot) {
        const auto diagonal=matrix(pivot,pivot);
        if(diagonal.scalar<=0)return false;
        for(std::size_t i=pivot+1;i<matrix.rows;++i) {
            const auto factor=field.divide(matrix(i,pivot),diagonal);
            for(std::size_t j=pivot+1;j<matrix.columns;++j)
                matrix(i,j)=field.add(matrix(i,j),field.negate(field.multiply(factor,matrix(pivot,j))));
        }
    }
    return true;
}

inline Json exactLinearLyapunov(ScalarContext& context,const Json& request) {
    const auto n=request.at("matrix_rows").get<std::size_t>();
    if(n<1||n>4||request.at("matrix_columns").get<std::size_t>()!=n||context.complex()||context.approximate())
        throw Error(1,"Exact Lyapunov certification needs a closed rational square matrix of order 1..4.");
    Field field(context);
    const auto a=exactRationalSquare(context,request.at("entries"),n);
    const auto q=request.contains("weight")?exactRationalSquare(context,request.at("weight"),n):exactIdentity(n);
    if(!positiveRationalDefinite(field,q))
        throw Error(1,"The exact Lyapunov weight must be symmetric positive definite.");
    ExactMatrix transposed(n,n);
    for(std::size_t i=0;i<n;++i)
        for(std::size_t j=0;j<n;++j)transposed(i,j)=a(j,i);
    const auto apply=[&](const ExactMatrix& p) {
        auto result=exactProduct(field,transposed,p);
        auto right=exactProduct(field,p,a);
        for(std::size_t k=0;k<result.entries.size();++k)
            result.entries[k]=field.add(result.entries[k],right.entries[k]);
        return result;
    };

    std::vector<std::pair<std::size_t,std::size_t>> indices;
    for(std::size_t i=0;i<n;++i)
        for(std::size_t j=i;j<n;++j)indices.emplace_back(i,j);
    const auto width=indices.size();
    ExactMatrix linear(width,width),rhs(width,1);
    for(std::size_t col=0;col<width;++col) {
        const auto [row,column]=indices[col];
        ExactMatrix generator(n,n);
        generator(row,column)=generator(column,row)=Number{1,0};
        const auto image=apply(generator);
        for(std::size_t equation=0;equation<width;++equation) {
            const auto [i,j]=indices[equation];
            linear(equation,col)=image(i,j);
        }
        rhs(col,0)=field.negate(q(row,column));
    }
    const auto reduction=exactReduce(field,linear);
    checkReduction(field,linear,reduction);
    const auto solution=exactSolve(field,linear,reduction,std::optional<ExactMatrix>(rhs));
    Json report={{"execution","completed"},{"representation","exact_rational_lyapunov"},
        {"coverage","complete_for_declared_scope"},{"verification","algebraic_certificate_verified"},
        {"evidence","exact_linear_solve_and_positivity_checked"},{"solution_kind",solution.kind},
        {"operator_rank",reduction.pivots.size()}};
    std::string outcome="not_hurwitz";
    if(solution.kind!="inconsistent") {
        ExactMatrix candidate(n,n);
        for(std::size_t k=0;k<width;++k) {
            const auto [i,j]=indices[k];
            candidate(i,j)=candidate(j,i)=solution.particular(k,0);
        }
        const auto image=apply(candidate);
        for(std::size_t k=0;k<image.entries.size();++k)
            if(field.add(image.entries[k],q.entries[k])!=Number{})
                throw Error(4,"The exact Lyapunov candidate failed direct matrix substitution.");
        report.update(exactMatrixRepresentation(context,field,candidate));
        if(positiveRationalDefinite(field,candidate)) {
            if(solution.kind!="unique")
                throw Error(4,"A positive definite Lyapunov solution must have a unique symmetric solve.");
            outcome="hurwitz_certified";
        }
    }
    report["outcome"]=outcome;
    report["text"]=outcome=="hurwitz_certified"?
        "Exact positive definite Lyapunov matrix certifies continuous-time asymptotic stability.":
        "Exact Lyapunov analysis excludes a Hurwitz matrix for the supplied positive definite weight.";
    return report;
}

inline Json commonLinearLyapunov(ScalarContext& context,const Json& request) {
    const auto n=request.at("matrix_columns").get<std::size_t>();
    const auto rows=request.at("matrix_rows").get<std::size_t>();
    if(!n||n>4||rows<n||rows%n||rows/n>8||context.complex()||context.approximate())
        throw Error(1,"A common Lyapunov test accepts 1 to 8 stacked rational square matrices of order 1 to 4.");
    const auto& entries=request.at("entries");
    if(!entries.is_array()||entries.size()!=rows*n)
        throw Error(1,"The stacked Lyapunov matrix dimensions disagree with their entries.");
    Field field(context);
    const auto rate=request.contains("rate")?
        rationalFromGraph(expressionGraph(context,parseExact(context,request.at("rate")))):Rational(0);
    if(rate<0)throw Error(1,"The requested Lyapunov decay rate must be nonnegative.");
    std::vector<ExactMatrix> vertices;
    std::vector<Json> sources;
    for(std::size_t start=0;start<entries.size();start+=n*n) {
        Json vertex=Json::array();
        for(std::size_t i=start;i<start+n*n;++i)vertex.push_back(entries[i]);
        vertices.push_back(exactRationalSquare(context,vertex,n));
        sources.push_back(std::move(vertex));
    }
    if(!context.conditions().empty())throw Error(1,"Common Lyapunov testing requires unconditional rational matrix data.");
    const auto supplied=request.contains("metric");
    Json result={{"representation","exact_common_quadratic_lyapunov"},{"execution","completed"},
        {"coverage","finite_candidate_search"},{"verification","inconclusive"},{"evidence","unchecked"},
        {"outcome",supplied?"witness_rejected":"no_certificate_found"},{"vertices",vertices.size()},
        {"tested_candidates",0},{"verified_vertices",0},{"failure_vertex",0},
        {"requested_rate",rate.str()}};

    const auto verify=[&](const ExactMatrix& metric) {
        result["tested_candidates"]=result["tested_candidates"].get<std::size_t>()+1;
        if(!positiveRationalDefinite(field,metric))return false;
        Json decrease=Json::array();
        for(std::size_t index=0;index<vertices.size();++index) {
            auto symmetric=exactProduct(field,metric,vertices[index]);
            ExactMatrix negative(n,n);
            for(std::size_t row=0;row<n;++row)
                for(std::size_t column=0;column<n;++column)
                    negative(row,column).scalar=-(symmetric(row,column).scalar+symmetric(column,row).scalar+
                        2*rate*metric(row,column).scalar);
            if(!positiveRationalDefinite(field,negative)) {
                result["failure_vertex"]=index+1;
                return false;
            }
            decrease.push_back(exactMatrixRepresentation(context,field,negative));
        }
        result.update(exactMatrixRepresentation(context,field,metric));
        result["verified_vertices"]=vertices.size();
        result["failure_vertex"]=0;
        result["decrease_matrices"]=std::move(decrease);
        result["coverage"]="convex_hull_of_supplied_vertices";
        result["verification"]="exact_positive_definiteness_checked";
        result["evidence"]="exact_identity_checked";
        result["outcome"]="common_certificate_verified";
        result["text"]="One exact positive metric verifies strict decrease at every vertex and across their convex hull.";
        return true;
    };

    if(supplied) {
        const auto metric=exactRationalSquare(context,request.at("metric"),n);
        if(!context.conditions().empty())throw Error(1,"A supplied metric must have unconditional rational entries.");
        verify(metric);
    } else if(!verify(exactIdentity(n))) {
        for(const auto& source:sources) {
            const auto certificate=exactLinearLyapunov(context,{{"entries",source},{"matrix_rows",n},{"matrix_columns",n}});
            if(certificate.at("outcome")=="hurwitz_certified"&&
               verify(exactRationalSquare(context,certificate.at("entries"),n)))break;
        }
    }
    if(!result.contains("text"))result["text"]="The tested candidates did not establish a common quadratic certificate.";
    return result;
}
