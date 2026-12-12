namespace differential_closure {
using RF=RationalFunction;
using Row=std::vector<RF>;
using Matrix=std::vector<Row>;

Matrix companion(ParameterField& field,const std::vector<Polynomial>& coefficients) {
    auto& ring=field.ring;
    const auto order=coefficients.size()-1;
    Matrix matrix(order,Row(order));
    for(std::size_t i=0;i+1<order;++i)matrix[i][i+1]=RF{1,{}};
    const auto leading=field.fromFraction({coefficients.back(),ring.constant(1)});
    const auto inverse=field.reciprocal(leading);
    for(std::size_t j=0;j<order;++j)
        matrix.back()[j]=field.negate(field.multiply(inverse,field.fromFraction({coefficients[j],ring.constant(1)})));
    return matrix;
}

Matrix combine(ParameterField& field,const Matrix& left,const Matrix& right,bool product) {
    const auto m=left.size(),n=right.size();
    if(!product) {
        Matrix matrix(m+n,Row(m+n));
        for(std::size_t i=0;i<m;++i)
            std::copy(left[i].begin(),left[i].end(),matrix[i].begin());
        for(std::size_t j=0;j<n;++j)
            std::copy(right[j].begin(),right[j].end(),matrix[m+j].begin()+m);
        return matrix;
    }
    Matrix matrix(m*n,Row(m*n));
    for(std::size_t i=0;i<m;++i)for(std::size_t j=0;j<n;++j) {
        auto& row=matrix[i*n+j];
        for(std::size_t k=0;k<m;++k)row[k*n+j]=left[i][k];
        for(std::size_t k=0;k<n;++k)row[i*n+k]=field.add(row[i*n+k],right[j][k]);
    }
    return matrix;
}

Row derivative(ParameterField& field,const Row& row,const Matrix& system) {
    Row next(row.size());
    for(std::size_t i=0;i<row.size();++i) {
        next[i]=field.add(next[i],metric_geometry::derivative(field,row[i],0));
        for(std::size_t j=0;j<row.size();++j)
            next[j]=field.add(next[j],field.multiply(row[i],system[i][j]));
    }
    return next;
}

void subtractScaled(ParameterField& field,Row& row,const Row& other,const RF& scale) {
    for(std::size_t i=0;i<row.size();++i) {
        field.ring.context.tick();
        row[i]=metric_geometry::difference(field,row[i],field.multiply(scale,other[i]));
    }
}

Row findRelation(ParameterField& field,Matrix& observed,Row initial,const Matrix& system) {
    struct Pivot {
        std::size_t column;
        Row normalized,combination;
    };
    std::vector<Pivot> pivots;
    const auto width=initial.size();
    for(std::size_t order=0;order<=width;++order) {
        observed.push_back(initial);
        auto row=initial;
        Row combination(width+1);
        combination[order]=RF{1,{}};
        for(const auto& pivot:pivots) {
            const auto coefficient=row[pivot.column];
            if(coefficient==RF{})continue;
            subtractScaled(field,row,pivot.normalized,coefficient);
            subtractScaled(field,combination,pivot.combination,coefficient);
        }
        const auto pivot=std::find_if(row.begin(),row.end(),[](const auto& x){return x!=RF{};});
        if(pivot==row.end()) {
            combination.resize(order+1);
            return combination;
        }
        const auto column=static_cast<std::size_t>(pivot-row.begin());
        const auto fraction=field.toFraction(*pivot);
        // Elimination is in Q(x). Clearing denominators in the final identity
        // removes temporary pivot exclusions; source leading guards are separate.
        const auto inverse=field.fromFraction({fraction.denominator,fraction.numerator});
        for(auto& entry:row)entry=field.multiply(entry,inverse);
        for(auto& entry:combination)entry=field.multiply(entry,inverse);
        pivots.push_back({column,std::move(row),std::move(combination)});
        initial=derivative(field,initial,system);
    }
    throw Error(4,"The differential closure exceeded its finite observation dimension.");
}

std::vector<Polynomial> polynomialRelation(ParameterField& field,const Row& relation) {
    auto& ring=field.ring;
    auto denominator=ring.constant(1);
    std::vector<Ring::Fraction> fractions;
    for(const auto& entry:relation) {
        auto fraction=field.toFraction(entry);
        const auto shared=ring.gcd(denominator,fraction.denominator);
        denominator=ring.multiply(ring.exactQuotient(std::move(denominator),shared),fraction.denominator);
        fractions.push_back(std::move(fraction));
    }
    std::vector<Polynomial> out;
    auto common=ring.zero();
    for(const auto& fraction:fractions) {
        out.push_back(ring.multiply(fraction.numerator,ring.exactQuotient(denominator,fraction.denominator)));
        common=ring.gcd(common,out.back());
    }
    if(common.empty()||out.back().empty())
        throw Error(4,"The differential closure produced a zero or incorrectly ordered operator.");
    for(auto& item:out)item=ring.exactQuotient(std::move(item),common);
    const auto leading=out.back().rbegin()->second;
    for(auto& item:out) {
        auto normalized=ring.zero();
        ring.addScaled(normalized,item,{},Rational(1)/leading);
        item=std::move(normalized);
    }
    return out;
}

Json certify(ParameterField& field,const Matrix& system,Row initial,std::string_view coverage) {
    auto& ring=field.ring;
    Matrix observed;
    const auto relation=findRelation(field,observed,std::move(initial),system);
    const auto coefficients=polynomialRelation(field,relation);

    Row residual(system.size());
    for(std::size_t k=0;k<coefficients.size();++k) {
        const auto scale=field.fromFraction({coefficients[k],ring.constant(1)});
        for(std::size_t j=0;j<residual.size();++j)
            residual[j]=field.add(residual[j],field.multiply(scale,observed[k][j]));
    }
    if(std::any_of(residual.begin(),residual.end(),[](const auto& item){return item!=RF{};}))
        throw Error(4,"The cleared differential operator failed exact verification on the observation rows.");

    auto report=result(ring,coefficients,"algebraic_certificate_verified",coverage);
    report["result_order"]=coefficients.size()-1;
    report["state_dimension"]=system.size();
    report["coefficient_order"]="ascending_derivative_order";
    report["verification_method"]="rational_observation_row_dependency";
    auto guards=Json::array();
    for(const auto& condition:ring.context.conditions())
        guards.push_back({{"relation",condition.relation},{"expression",ring.context.source(condition.expression)}});
    report["conditions"]=std::move(guards);
    return report;
}

Json compute(Ring& ring,const Json& request) {
    if(ring.ids.size()!=1||!request.contains("right")||!request.contains("closure"))
        throw Error(1,"Differential closure needs two operators and one declared real coordinate.");
    const auto mode=request.at("closure").get<std::string>();
    if(mode!="sum"&&mode!="product")throw Error(1,"Differential closure is sum or product.");
    const auto left=differential_operator::readOperator(ring,request.at("entries"));
    const auto right=differential_operator::readOperator(ring,request.at("right"));
    differential_operator::requireExact(ring);
    const auto m=differential_operator::operatorOrder(left),n=differential_operator::operatorOrder(right);
    if(m<1||m>4||n<1||n>4)
        throw Error(1,"Differential closure needs two nonzero operators of order one through four.");
    ParameterField field{ring};
    const auto a=companion(field,left),b=companion(field,right);
    const bool product=mode=="product";
    const auto system=combine(field,a,b,product);
    Row initial(system.size());
    initial[0]=RF{1,{}};
    if(!product)initial[a.size()]=RF{1,{}};
    auto report=certify(field,system,std::move(initial),"closure_on_regular_input_domains");
    report["left_order"]=m;
    report["right_order"]=n;
    report["closure"]=mode;
    return report;
}

Polynomial substitute(Ring& ring,const Polynomial& polynomial,const Polynomial& map) {
    auto value=ring.zero();
    const auto highest=polynomial.empty()?0:polynomial.rbegin()->first[0];
    for(int k=highest;k>=0;--k) {
        value=ring.multiply(value,map);
        Monomial power{};
        power[0]=static_cast<std::uint8_t>(k);
        if(const auto coefficient=polynomial.find(power);coefficient!=polynomial.end())
            ring.addTerm(value,{},coefficient->second);
    }
    return value;
}

Json transform(Ring& ring,const Json& request) {
    if(ring.ids.size()!=1)
        throw Error(1,"A differential transformation needs one declared real variable.");
    const auto mode=request.at("transform").get<std::string>();
    const bool pullback=mode=="polynomial_pullback";
    if((!pullback&&mode!="derivative"&&mode!="antiderivative")||pullback!=request.contains("map"))
        throw Error(1,"Choose derivative, antiderivative, or a polynomial pullback with a map.");
    auto coefficients=differential_operator::readOperator(ring,request.at("entries"));
    const auto order=differential_operator::operatorOrder(coefficients);
    if(order<1||order>4)
        throw Error(1,"Differential transforms require a source operator of order one through four.");

    Polynomial rate=ring.constant(1);
    if(pullback) {
        const auto map=ring.polynomial(request.at("map"));
        for(auto& coefficient:coefficients)coefficient=substitute(ring,coefficient,map);
        if(coefficients.back().empty())
            throw Error(2,"The polynomial map lies entirely in the singular set of the input equation.");
        rate=ring.derivative(map,0);
    }
    differential_operator::requireExact(ring);
    ParameterField field{ring};
    auto system=companion(field,coefficients);
    Row observation(system.size());
    observation.front()=RF{1,{}};
    if(mode=="derivative")observation=derivative(field,observation,system);
    if(mode=="antiderivative") {
        for(auto& row:system)row.emplace_back();
        system.push_back(observation);
        system.back().emplace_back();
        observation.front()=RF{};
        observation.push_back(RF{1,{}});
    }
    if(pullback) {
        const auto scale=field.fromFraction({std::move(rate),ring.constant(1)});
        for(auto& row:system)for(auto& entry:row)entry=field.multiply(entry,scale);
    }
    auto report=certify(field,system,std::move(observation),"transformation_on_regular_input_domains");
    report["left_order"]=order;
    report["transform"]=mode;
    return report;
}
} // namespace differential_closure