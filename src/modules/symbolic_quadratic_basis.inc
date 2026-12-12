// Included by the algebra structure kernel next to the rational basis transform.

namespace quadratic_basis {
using quadratic_field::ExactMatrix;
using quadratic_field::Field;
using quadratic_field::Number;
using quadratic_field::exactProduct;

struct Term {
    std::size_t left,right,output;
    Number coefficient;
};

ExactMatrix column(const ExactMatrix& matrix,std::size_t at) {
    ExactMatrix result(matrix.rows,1);
    for(std::size_t row=0;row<matrix.rows;++row) result(row,0)=matrix(row,at);
    return result;
}

ExactMatrix transpose(const ExactMatrix& matrix) {
    ExactMatrix result(matrix.columns,matrix.rows);
    for(std::size_t i=0;i<matrix.rows;++i)
        for(std::size_t j=0;j<matrix.columns;++j) result(j,i)=matrix(i,j);
    return result;
}

ExactMatrix multiply(Field& field,const std::vector<Term>& terms,const ExactMatrix& lhs,
                     std::size_t leftColumn,const ExactMatrix& rhs,std::size_t rightColumn) {
    ExactMatrix result(lhs.rows,1);
    field.tick(terms.size());
    for(const auto& term:terms) {
        const auto& left=lhs(term.left,leftColumn);
        const auto& right=rhs(term.right,rightColumn);
        if(left==Number{}||right==Number{}) continue;
        auto& output=result(term.output,0);
        output=field.add(output,field.multiply(field.multiply(left,right),term.coefficient));
    }
    return result;
}

void verify(const ExactMatrix& found,const ExactMatrix& expected,const char* message) {
    if(found!=expected) throw Error(4,message);
}

std::string embeddedSource(const Number& value,const std::string& generator) {
    if(value.radical==0) return value.scalar.str();
    return "("+value.scalar.str()+")+("+value.radical.str()+")*("+generator+")";
}

Json serialize(const ExactMatrix& matrix,const std::string& generator,std::size_t& outputBytes) {
    Json entries=Json::array(),coefficients=Json::array();
    for(const auto& value:matrix.entries) {
        auto source=embeddedSource(value,generator);
        auto pair=Field::pair(value);
        outputBytes+=source.size()+pair.at(0).get_ref<const std::string&>().size()+
            pair.at(1).get_ref<const std::string&>().size();
        if(outputBytes>1024*1024) throw Error(7,"The quadratic basis certificate exceeds its output allowance.");
        entries.push_back(std::move(source));
        coefficients.push_back(std::move(pair));
    }
    return {{"entries",std::move(entries)},{"coefficient_pairs",std::move(coefficients)},
            {"rows",matrix.rows},{"columns",matrix.columns}};
}

ExactMatrix readMetadata(ScalarContext& context,const Json& raw,std::size_t n,bool matrix) {
    if(!raw.is_array()||raw.size()!=n)
        throw Error(1,"The source algebra metadata has the wrong dimension.");
    ExactMatrix result(n,matrix?n:1);
    const auto number=[&](const Json& entry) {
        return Number{quadratic_field::rationalFromGraph(expressionGraph(context,readRational(context,entry))),0};
    };
    for(std::size_t i=0;i<n;++i) {
        if(!matrix) {
            result(i,0)=number(raw.at(i));
            continue;
        }
        const auto& row=raw.at(i);
        if(!row.is_array()||row.size()!=n)
            throw Error(1,"Source algebra metadata must be an n by n matrix.");
        for(std::size_t j=0;j<n;++j) result(i,j)=number(row.at(j));
    }
    return result;
}

Json transform(ScalarContext& context,const Json& request) {
    const auto n=request.at("dimension").get<std::size_t>();
    if(n<1||n>8) throw Error(7,"Quadratic basis changes support algebra dimensions 1 through 8.");
    if(context.approximate()||context.complex())
        throw Error(1,"A quadratic basis change requires exact real entries.");
    const auto embedding=request.value("embedding",std::string{});
    if(embedding!="positive_real"&&embedding!="negative_real")
        throw Error(1,"Specify the positive_real or negative_real embedding of a real quadratic field.");
    const bool formal=request.contains("generator");
    const auto generator=request.value("generator",std::string("quadratic_basis_generator"));
    (void)context.variable(generator);
    Field field(context,request,generator);
    const Table table(context,request);

    const auto& entries=request.at("point");
    if(!entries.is_array()||entries.size()!=n*n)
        throw Error(1,"The exact basis matrix must be n by n.");
    ExactMatrix basis(n,n);
    for(std::size_t i=0;i<entries.size();++i) {
        const auto input=quadratic_field::parseExact(context,entries.at(i));
        if(!formal&&!context.symbols(input).empty())
            throw Error(1,"Supply an explicit generator option for a symbolic quadratic basis entry.");
        basis.entries[i]=quadratic_field::closed(quadratic_field::read(field,expressionGraph(context,input),{}));
    }
    if(context.approximate()) throw Error(1,"A quadratic basis change requires exact entries.");
    const auto verifiedConditions=quadratic_field::verifyConditions(context,field);
    const auto reduction=quadratic_field::exactReduce(field,basis);
    quadratic_field::checkReduction(field,basis,reduction);
    Json result=field.basisMetadata();
    const auto installedGenerator=result.at("embedded_generator").get<std::string>();
    result["execution"]="completed";
    result["representation"]="exact_expression";
    result["coverage"]="complete_for_declared_scope";
    result["evidence"]="exact_identity_checked";
    result["certificate_kind"]="quadratic_change_of_basis";
    result["algebra_id"]=request.at("algebra_id");
    result["rank"]=reduction.pivots.size();
    result["definition"]="Columns of T are new basis vectors in old coordinates. Product row i*n+j stores the new coordinates of the ordered pair (i,j) using zero-based indices.";
    result["verified_input_conditions"]=verifiedConditions;
    result["conditions"]=Json::array();
    if(reduction.pivots.size()!=n) {
        result["outcome"]="singular";
        result["verification"]="exact_rank_verified";
        result["diagnostic"]="The supplied exact quadratic basis matrix is singular.";
        result["invertible"]=false;
        result["products_verified"]=0;
        return result;
    }

    const auto identity=quadratic_field::exactIdentity(n);
    const auto& inverse=reduction.transform;
    verify(exactProduct(field,basis,inverse),identity,"The exact quadratic right inverse failed its residual check.");
    verify(exactProduct(field,inverse,basis),identity,"The exact quadratic left inverse failed its residual check.");

    std::vector<Term> terms;
    for(std::size_t i=0;i<n;++i) for(std::size_t j=0;j<n;++j)
        for(const auto& value:table.product(i,j)) {
            const auto coefficient=quadratic_field::rationalFromGraph(expressionGraph(context,value.value));
            terms.push_back({i,j,value.output,{coefficient,0}});
        }
    ExactMatrix products(n*n,n);
    for(std::size_t i=0;i<n;++i) for(std::size_t j=0;j<n;++j) {
        const auto oldProduct=multiply(field,terms,basis,i,basis,j);
        const auto newProduct=exactProduct(field,inverse,oldProduct);
        verify(exactProduct(field,basis,newProduct),oldProduct,"An ordered quadratic basis product did not reconstruct.");
        for(std::size_t k=0;k<n;++k) products(i*n+j,k)=newProduct(k,0);
    }

    std::size_t outputBytes=0;
    result.update(serialize(products,installedGenerator,outputBytes));
    auto matrices=Json::object();
    const auto save=[&](const char* name,const ExactMatrix& value) {
        matrices[name]=serialize(value,installedGenerator,outputBytes);
    };
    save("basis_matrix",basis);
    save("inverse_basis",inverse);
    const auto metadata=request.value("basis_metadata",Json::object());
    if(metadata.contains("unit")&&!metadata.at("unit").is_null()) {
        const auto source=readMetadata(context,metadata.at("unit"),n,false);
        const auto unit=exactProduct(field,inverse,source);
        verify(exactProduct(field,basis,unit),source,"The transformed unit failed exact reconstruction.");
        for(std::size_t i=0;i<n;++i) {
            const auto e=column(basis,i);
            verify(multiply(field,terms,source,0,basis,i),e,"The source unit failed a left identity check.");
            verify(multiply(field,terms,basis,i,source,0),e,"The source unit failed a right identity check.");
        }
        save("unit",unit);
    }
    if(metadata.contains("conjugation")&&!metadata.at("conjugation").is_null()) {
        const auto source=readMetadata(context,metadata.at("conjugation"),n,true);
        const auto image=exactProduct(field,source,basis);
        const auto conjugation=exactProduct(field,inverse,image);
        verify(exactProduct(field,basis,conjugation),image,"The transformed conjugation failed exact reconstruction.");
        save("conjugation",conjugation);
    }
    if(metadata.contains("metric")&&!metadata.at("metric").is_null()) {
        const auto source=readMetadata(context,metadata.at("metric"),n,true);
        const auto metric=exactProduct(field,transpose(basis),exactProduct(field,source,basis));
        verify(exactProduct(field,transpose(inverse),exactProduct(field,metric,inverse)),source,
               "The transformed metric failed exact reconstruction.");
        save("metric",metric);
    }
    result["matrices"]=std::move(matrices);
    result["outcome"]="transformed";
    result["verification"]="exact_residual_verified";
    result["invertible"]=true;
    result["products_verified"]=n*n;
    return result;
}
}
