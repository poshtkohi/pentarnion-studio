// Included by the algebra structure kernel after its exact matrix helpers.

Vector readIsomorphismUnit(ScalarContext& context, const Json& table, std::size_t dimension) {
    Vector unit;
    if(!table.contains("unit")||table.at("unit").is_null()) return unit;
    const auto& raw=table.at("unit");
    if(!raw.is_array()||raw.size()!=dimension) throw Error(1,"The declared exact unit has the wrong dimension.");
    for(const auto& coordinate:raw) unit.push_back(readRational(context,coordinate));
    return unit;
}

void checkIsomorphismUnit(ScalarContext& context, const Table& table, const Vector& unit) {
    const auto n=table.dimension();
    for(std::size_t col=0;col<n;++col) {
        const auto e=basisVector(context,n,col);
        const auto left=table.multiply(unit,e),right=table.multiply(e,unit);
        for(std::size_t row=0;row<n;++row)
            if(!context.equal(left[row],e[row])||!context.equal(right[row],e[row]))
                throw Error(1,"A supplied unit fails an exact two-sided identity check.");
    }
}

Json verifyIsomorphism(ScalarContext& context,const Json& request) {
    const auto& sourceData=request.at("source");
    const auto& targetData=request.at("target");
    const auto ns=sourceData.at("dimension").get<std::size_t>();
    const auto nt=targetData.at("dimension").get<std::size_t>();
    if(!ns||!nt||ns>8||nt>8)
        throw Error(7,"Exact isomorphism verification supports algebra dimensions 1 through 8.");
    if(context.complex()||context.approximate()||
       sourceData.at("coefficient_domain")!="rational"||targetData.at("coefficient_domain")!="rational")
        throw Error(1,"Exact isomorphism verification requires two rational algebra tables and an exact real linear map.");

    Json result{{"execution","completed"},{"representation","exact_isomorphism_certificate"},
        {"coverage","one_candidate"},{"evidence","exact_identity_checked"},
        {"certificate_kind","algebra_isomorphism"},{"source_algebra_id",sourceData.at("algebra_id")},
        {"target_algebra_id",targetData.at("algebra_id")},{"invertible",false},
        {"products_verified",0},{"first_failed_left",0},{"first_failed_right",0},
        {"unit_check","not_checked"},{"conditions",Json::array()},
        {"definition","Columns of T give the target coordinates of each source basis vector. Residuals are T(ab)-(Ta)(Tb)."}};
    if(ns!=nt) {
        result["outcome"]="dimension_mismatch";
        result["verification"]="exact_dimension_obstruction";
        result["diagnostic"]="The two algebras have different dimensions.";
        return result;
    }

    const Table source(context,sourceData),target(context,targetData);
    const auto n=ns;
    const auto& entries=request.at("point");
    if(!entries.is_array()||entries.size()!=n*n)
        throw Error(1,"An isomorphism candidate between these algebras must be n by n.");
    Vector map;
    Matrix matrix(n),identity;
    map.reserve(n*n);
    identity.reserve(n);
    for(std::size_t i=0;i<n;++i) {
        identity.push_back(basisVector(context,n,i));
        for(std::size_t j=0;j<n;++j) {
            auto value=readRational(context,entries.at(i*n+j));
            map.push_back(value);
            matrix[i].push_back(std::move(value));
        }
    }
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"The linear map needs closed exact rational coefficients with all domain conditions resolved.");
    const auto determinant=context.determinant(matrix);
    result["determinant"]=context.source(determinant);
    if(context.isZero(determinant)) {
        result["outcome"]="singular_candidate";
        result["verification"]="exact_singularity_verified";
        result["diagnostic"]="The supplied linear map is singular.";
        return result;
    }

    const auto inverseMatrix=context.linearSolve(std::move(matrix),identity);
    Vector inverse;
    inverse.reserve(n*n);
    for(const auto& row:inverseMatrix) inverse.insert(inverse.end(),row.begin(),row.end());
    std::vector<Vector> mapped;
    mapped.reserve(n);
    for(const auto& e:identity) {
        auto image=applyLinear(context,map,e);
        verifyEquation(context,applyLinear(context,inverse,image),e);
        verifyEquation(context,applyLinear(context,map,applyLinear(context,inverse,e)),e);
        mapped.push_back(std::move(image));
    }
    result["invertible"]=true;
    std::size_t verified=0;
    bool foundFailure=false;
    for(std::size_t i=0;i<n;++i) for(std::size_t j=0;j<n;++j) {
        context.tick();
        auto residual=applyLinear(context,map,source.multiply(identity[i],identity[j]));
        const auto targetProduct=target.multiply(mapped[i],mapped[j]);
        bool equal=true;
        for(std::size_t k=0;k<n;++k) {
            residual[k]=context.sub(residual[k],targetProduct[k]);
            equal=equal&&context.isZero(residual[k]);
        }
        if(equal) ++verified;
        else if(!foundFailure) {
            foundFailure=true;
            result["first_failed_left"]=i+1;
            result["first_failed_right"]=j+1;
            result["witness"]={{"rows",n},{"columns",1},{"entries",expressionEntries(context,residual)}};
        }
    }
    result["products_verified"]=verified;
    if(foundFailure) {
        result["outcome"]="candidate_not_multiplicative";
        result["verification"]="exact_counterexample";
        result["diagnostic"]="The first reported ordered basis product gives a nonzero exact residual.";
        return result;
    }

    const auto sourceUnit=readIsomorphismUnit(context,sourceData,n);
    const auto targetUnit=readIsomorphismUnit(context,targetData,n);
    if(!sourceUnit.empty()) checkIsomorphismUnit(context,source,sourceUnit);
    if(!targetUnit.empty()) checkIsomorphismUnit(context,target,targetUnit);
    if(!sourceUnit.empty()) {
        const auto transported=applyLinear(context,map,sourceUnit);
        checkIsomorphismUnit(context,target,transported);
        if(!targetUnit.empty()) verifyEquation(context,transported,targetUnit);
        result["unit_check"]=targetUnit.empty()?"transported_source_unit_checked":"both_declared_units_checked";
    } else if(!targetUnit.empty()) {
        checkIsomorphismUnit(context,source,applyLinear(context,inverse,targetUnit));
        result["unit_check"]="transported_target_unit_checked";
    } else result["unit_check"]="neither_unit_declared";

    result["rows"]=n;
    result["columns"]=n;
    result["entries"]=expressionEntries(context,map);
    result["inverse"]={{"rows",n},{"columns",n},{"entries",expressionEntries(context,inverse)}};
    result["outcome"]="certified_isomorphism";
    result["verification"]="exact_residual_verified";
    return result;
}
