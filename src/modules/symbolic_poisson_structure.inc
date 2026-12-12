// Included after the exact rational metric helpers.
namespace poisson_structure {
using RF=RationalFunction;
using Matrix=quadratic_field::CertifiedMatrix<RF>;

RF read(ParameterField& field,const Json& entry) {
    auto fraction=readRationalFunction(field.ring,entry);
    for(const auto& polynomial:{&fraction.numerator,&fraction.denominator}) {
        if(polynomial->size()>128||std::any_of(polynomial->begin(),polynomial->end(),[](const auto& term) {
            return degree(term.first)>16;
        }))throw Error(7,"A Poisson operand exceeds degree 16 or 128 terms.");
    }
    return field.fromFraction(std::move(fraction));
}

std::vector<RF> fieldOf(ParameterField& field,const Matrix& tensor,const RF& function) {
    std::vector<RF> gradient(tensor.rows),result(tensor.rows);
    for(std::size_t i=0;i<tensor.rows;++i)gradient[i]=metric_geometry::derivative(field,function,i);
    for(std::size_t i=0;i<tensor.rows;++i)
        for(std::size_t j=0;j<tensor.columns;++j)
            result[i]=field.add(result[i],field.multiply(tensor(i,j),gradient[j]));
    return result;
}

bool zero(const RF& value) {
    return value==RF{};
}

Json matrixJson(ParameterField& field,std::size_t rows,std::size_t columns,std::span<const RF> values) {
    auto entries=Json::array();
    for(const auto& value:values)entries.push_back(field.source(value));
    return {{"rows",rows},{"columns",columns},{"entries",std::move(entries)}};
}

struct Search {
    std::optional<RF> hamiltonian;
    std::vector<RF> casimirs;
};

Search search(ParameterField& field,const Matrix& tensor,const std::vector<RF>& dynamics,unsigned degreeLimit) {
    auto& ring=field.ring;
    const auto polynomial=[&](const RF& value) {
        auto fraction=field.toFraction(value);
        if(fraction.denominator!=ring.constant(1))
            throw Error(1,"The polynomial Poisson ansatz needs polynomial tensor and field entries.");
        return std::move(fraction.numerator);
    };
    for(std::size_t i=0;i<tensor.rows;++i)for(std::size_t j=0;j<tensor.columns;++j)
        (void)polynomial(tensor(i,j));
    for(const auto& value:dynamics)(void)polynomial(value);
    const auto terms=ansatz(ring,degreeLimit);
    const auto useTarget=!dynamics.empty();
    const auto width=terms.size()+static_cast<std::size_t>(useTarget);
    std::map<std::pair<std::size_t,Monomial>,std::vector<Rational>> determining;
    const auto appendColumn=[&](std::size_t column,const std::vector<RF>& image) {
        for(std::size_t i=0;i<image.size();++i)
            for(const auto& [powers,coefficient]:polynomial(image[i])) {
                ring.context.tick();
                determining.try_emplace(std::pair{i,powers},width,0).first->second[column]=coefficient;
                if(determining.size()>2048)throw Error(7,"The Poisson ansatz exceeds 2048 determining equations.");
            }
    };
    const auto asFunction=[&](std::span<const Rational> coefficients) {
        auto candidate=ring.zero();
        for(std::size_t i=0;i<terms.size();++i)ring.addTerm(candidate,terms[i],coefficients[i]);
        return field.fromFraction({std::move(candidate),ring.constant(1)});
    };
    std::vector<Rational> coordinate(terms.size());
    for(std::size_t j=0;j<terms.size();++j) {
        coordinate[j]=1;
        appendColumn(j,fieldOf(field,tensor,asFunction(coordinate)));
        coordinate[j]=0;
    }
    if(useTarget) {
        auto negative=dynamics;
        for(auto& value:negative)value=field.negate(std::move(value));
        appendColumn(width-1,negative);
    }
    ExactRows equations;
    for(auto& [key,row]:determining) {
        (void)key;
        equations.push_back(std::move(row));
    }
    const auto kernel=exactKernel(ring,std::move(equations),width);
    Search result;
    const std::vector<Rational>* particular=nullptr;
    if(useTarget) {
        const auto found=std::find_if(kernel.basis.begin(),kernel.basis.end(),[](const auto& value) {
            return value.back()!=0;
        });
        if(found!=kernel.basis.end()) {
            particular=&*found;
            auto normalized=*particular;
            for(auto& entry:normalized)entry/=particular->back();
            result.hamiltonian=asFunction(normalized);
            if(fieldOf(field,tensor,*result.hamiltonian)!=dynamics)
                throw Error(4,"A polynomial Hamiltonian failed exact vector-field verification.");
        }
    }
    for(const auto& row:kernel.basis) {
        if(&row==particular)continue;
        auto homogeneous=row;
        if(useTarget&&row.back()!=0) {
            if(!particular)throw Error(4,"A polynomial Casimir resolved to an affine direction.");
            const auto multiplier=row.back()/particular->back();
            for(std::size_t i=0;i<row.size();++i)homogeneous[i]-=multiplier*particular->at(i);
        }
        auto casimir=asFunction(homogeneous);
        const auto residual=fieldOf(field,tensor,casimir);
        if(zero(casimir)||!std::all_of(residual.begin(),residual.end(),zero))
            throw Error(4,"A polynomial Casimir failed exact verification.");
        result.casimirs.push_back(std::move(casimir));
    }
    return result;
}

Json compute(Ring& ring,const Json& request) {
    const auto n=ring.ids.size();
    const auto& entries=request.at("entries");
    const auto degreeLimit=request.value("degree",0u);
    if(ring.context.complex()||ring.context.approximate()||n<2||n>6||
       request.value("rows",std::size_t{})!=n||request.value("columns",std::size_t{})!=n||
       !entries.is_array()||entries.size()!=n*n||degreeLimit>3||
       (request.contains("degree")&&degreeLimit==0))
        throw Error(1,"Use a real exact Poisson matrix on 2..6 coordinates and optional polynomial degree 1..3.");
    if(request.contains("dynamics")&&!request.contains("hamiltonian")&&!degreeLimit)
        throw Error(1,"Supply a Hamiltonian or a polynomial degree when specifying dynamics.");
    ParameterField field{ring};
    Matrix tensor(n,n);
    std::vector<RF> original,skew,jacobi;
    for(std::size_t i=0;i<n;++i)for(std::size_t j=0;j<n;++j) {
        tensor(i,j)=read(field,entries.at(i*n+j));
        original.push_back(tensor(i,j));
    }
    for(std::size_t i=0;i<n;++i)for(std::size_t j=0;j<n;++j)
        skew.push_back(field.add(tensor(i,j),tensor(j,i)));
    const bool isSkew=std::all_of(skew.begin(),skew.end(),zero);
    auto triples=Json::array();
    if(isSkew)for(std::size_t i=0;i<n;++i)for(std::size_t j=i+1;j<n;++j)for(std::size_t k=j+1;k<n;++k) {
        RF residual;
        for(std::size_t ell=0;ell<n;++ell) {
            residual=field.add(residual,field.multiply(tensor(i,ell),metric_geometry::derivative(field,tensor(j,k),ell)));
            residual=field.add(residual,field.multiply(tensor(j,ell),metric_geometry::derivative(field,tensor(k,i),ell)));
            residual=field.add(residual,field.multiply(tensor(k,ell),metric_geometry::derivative(field,tensor(i,j),ell)));
        }
        jacobi.push_back(std::move(residual));
        triples.push_back({i+1,j+1,k+1});
    }
    const bool valid=isSkew&&std::all_of(jacobi.begin(),jacobi.end(),zero);
    auto report=status("exact_residual_verified","supplied_poisson_tensor_and_bounded_polynomial_ansatz");
    report.update(matrixJson(field,n,n,original));
    auto matrices=Json::object();
    matrices["skew_residual"]=matrixJson(field,n,n,skew);
    if(isSkew)matrices["jacobi_residual"]=matrixJson(field,jacobi.size(),1,jacobi);
    report["jacobi_triples"]=std::move(triples);
    report["dimension"]=n;
    report["poisson_status"]=!isSkew?"not_skew":valid?"verified":"jacobi_failed";
    report["hamiltonian_status"]="not_requested";
    report["casimir_status"]="not_requested";
    report["search_status"]="not_requested";
    report["search_degree"]=degreeLimit;
    report["casimir_dimension"]=0;
    report["evidence"]="exact_identity_checked";

    const auto readVector=[&](const char* key) {
        std::vector<RF> result;
        if(!request.contains(key))return result;
        const auto& selected=request.at(key);
        if(!selected.is_array()||selected.empty()||selected.size()>8||
           (std::string_view(key)=="dynamics"&&selected.size()!=n))
            throw Error(1,"A vector must have one entry per coordinate or at most eight Casimir candidates.");
        for(const auto& entry:selected)result.push_back(read(field,entry));
        return result;
    };
    std::optional<RF> hamiltonian;
    if(request.contains("hamiltonian"))hamiltonian=read(field,request.at("hamiltonian"));
    const auto dynamics=readVector("dynamics");
    const auto candidates=readVector("casimirs");
    if(!valid) {
        if(hamiltonian||!dynamics.empty())report["hamiltonian_status"]="not_poisson";
        if(!candidates.empty())report["casimir_status"]="not_poisson";
        if(degreeLimit)report["search_status"]="not_poisson";
    } else {
        if(degreeLimit) {
            const auto target=hamiltonian?std::vector<RF>{}:dynamics;
            const auto found=search(field,tensor,target,degreeLimit);
            matrices["casimir_basis"]=matrixJson(field,found.casimirs.size(),1,found.casimirs);
            report["casimir_dimension"]=found.casimirs.size();
            report["search_status"]="completed";
            if(!target.empty()) {
                if(found.hamiltonian)hamiltonian=*found.hamiltonian;
                else report["hamiltonian_status"]="no_match_within_degree";
            }
        }
        if(hamiltonian) {
            report["hamiltonian"]=field.source(*hamiltonian);
            auto computed=fieldOf(field,tensor,*hamiltonian);
            matrices["hamiltonian_field"]=matrixJson(field,n,1,computed);
            report["hamiltonian_status"]="constructed";
            if(!dynamics.empty()) {
                for(std::size_t i=0;i<n;++i)computed[i]=metric_geometry::difference(field,computed[i],dynamics[i]);
                matrices["field_residual"]=matrixJson(field,n,1,computed);
                report["hamiltonian_status"]=std::all_of(computed.begin(),computed.end(),zero)?"matched":"mismatch";
            }
        }
        if(!candidates.empty()) {
            std::vector<RF> residuals(n*candidates.size());
            auto flags=Json::array();
            for(std::size_t j=0;j<candidates.size();++j) {
                const auto residual=fieldOf(field,tensor,candidates[j]);
                flags.push_back(std::all_of(residual.begin(),residual.end(),zero));
                for(std::size_t i=0;i<n;++i)residuals[i*candidates.size()+j]=residual[i];
            }
            matrices["casimir_residual"]=matrixJson(field,n,candidates.size(),residuals);
            report["casimir_status"]=std::all_of(residuals.begin(),residuals.end(),zero)?"verified":"mismatch";
            report["casimir_verified"]=std::move(flags);
        }
    }
    report["matrices"]=std::move(matrices);
    checkRationalFunctionExclusions(ring);
    auto guards=Json::array();
    for(const auto& condition:ring.context.conditions())
        guards.push_back({{"relation",condition.relation},{"expression",ring.context.source(condition.expression)}});
    report["conditions"]=std::move(guards);
    return report;
}
} // namespace poisson_structure
