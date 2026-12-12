namespace differential_flow_search {
Integer positiveGcd(Integer a,Integer b) {
    while(b!=0) {
        Integer remainder=a%b;
        a=std::move(b);
        b=std::move(remainder);
    }
    return a;
}

Json rationalIntegrals(Ring& ring,const Json& request) {
    const auto flow=ring.polynomials(request.at("entries"),6);
    const auto n=ring.ids.size();
    if(n<2||n>6||flow.size()!=n)throw Error(1,"A rational integral search needs an exact field in 2..6 states.");
    auto candidates=ring.polynomials(request.value("factors",Json::array()),12);
    for(std::size_t i=0;i<n;++i) {
        Monomial coordinate{};
        coordinate[i]=1;
        auto entry=ring.zero();
        ring.addTerm(entry,coordinate,1);
        candidates.push_back(std::move(entry));
    }
#ifdef PENTA_HAVE_FLINT
    for(const auto& component:flow) {
        if(constantPolynomial(component)||component.size()>40||maxPolynomialDegree(component)>8)continue;
        try {
            requireBoundedFactorInput(ring,component,6,8);
        } catch(const Error& failure) {
            if(failure.status!=7)throw;
            continue;
        }
        const auto factors=factorWithFlint(ring,component,false,8);
        auto product=ring.constant(component.rbegin()->second);
        for(const auto& factor:factors)
            product=ring.multiply(product,ring.power(factor.value,factor.multiplicity));
        if(product!=component)throw Error(4,"A Darboux seed factorization failed exact reconstruction.");
        for(const auto& factor:factors)if(candidates.size()<32)candidates.push_back(factor.value);
    }
#endif
    differential_operator::requireExact(ring);
    std::vector<Polynomial> factors,cofactors;
    for(auto& candidate:candidates) {
        if(constantPolynomial(candidate))continue;
        if(candidate.size()>128||maxPolynomialDegree(candidate)>12)
            throw Error(7,"Darboux seeds are limited to 128 terms and degree twelve.");
        candidate=ring.monic(candidate);
        if(std::ranges::find(factors,candidate)!=factors.end())continue;
        const auto differentiated=lieDerivative(ring,candidate,flow);
        auto division=ring.divide(differentiated,{candidate});
        if(!division.remainder.empty())continue;
        verifyCombination(ring,differentiated,division.remainder,{candidate},division.quotients);
        factors.push_back(std::move(candidate));
        cofactors.push_back(std::move(division.quotients.front()));
    }
    std::map<Monomial,std::vector<Rational>> equations;
    for(std::size_t i=0;i<cofactors.size();++i)
        for(const auto& [powers,coefficient]:cofactors[i])
            equations.try_emplace(powers,cofactors.size(),0).first->second[i]=coefficient;
    ExactRows rows;
    for(auto& [powers,row]:equations) {
        (void)powers;
        rows.push_back(std::move(row));
    }
    const auto kernel=exactKernel(ring,std::move(rows),factors.size());
    auto entries=Json::array(),certificates=Json::array(),conditions=Json::array();
    for(const auto& row:kernel.basis) {
        Integer scale=1;
        for(const auto& value:row) {
            const Integer divisor=denominator(value);
            scale=(scale/positiveGcd(scale,divisor))*divisor;
            checkCoefficient(Rational(scale));
        }
        std::vector<int> exponents;
        unsigned total=0;
        for(const auto& value:row) {
            const Integer exact=numerator(value)*(scale/denominator(value));
            if(abs(exact)>16) { total=17; break; }
            const auto k=exact.convert_to<int>();
            exponents.push_back(k);
            total+=static_cast<unsigned>(std::abs(k));
        }
        if(total>16)continue;
        auto numerator=ring.constant(1),denominator=ring.constant(1);
        for(std::size_t j=0;j<exponents.size();++j) {
            auto& part=exponents[j]<0?denominator:numerator;
            if(exponents[j])part=ring.multiply(part,ring.power(factors[j],static_cast<unsigned>(std::abs(exponents[j]))));
        }
        const auto fraction=canonicalRationalFunction(ring,{numerator,denominator});
        if(constantPolynomial(fraction.numerator)&&constantPolynomial(fraction.denominator))continue;
        auto residual=ring.multiply(lieDerivative(ring,fraction.numerator,flow),fraction.denominator);
        ring.addScaled(residual,ring.multiply(fraction.numerator,lieDerivative(ring,fraction.denominator,flow)),{},-1);
        if(!residual.empty())throw Error(4,"A rational first integral failed its exact derivative identity.");
        ParameterField field{ring};
        const auto source=field.source(field.fromFraction(fraction));
        if(std::ranges::find(entries,Json(source))!=entries.end())continue;
        entries.push_back(source);
        const auto guard=ring.source(fraction.denominator);
        if(!constantPolynomial(fraction.denominator))conditions.push_back({{"relation","nonzero"},{"expression",guard}});
        certificates.push_back({{"exponents",exponents},{"numerator",ring.source(fraction.numerator)},{"denominator",guard}});
    }
    auto report=status("algebraic_certificate_verified","verified_darboux_factor_products_from_bounded_seeds");
    report["outcome"]=entries.empty()?"bounded_search_empty":"verified_integrals";
    report["rows"]=entries.size();
    report["columns"]=1;
    report["entries"]=std::move(entries);
    report["conditions"]=std::move(conditions);
    report["factor_count"]=factors.size();
    report["factors"]=ring.sources(factors);
    report["cofactors"]=ring.sources(cofactors);
    report["integral_certificates"]=std::move(certificates);
    return report;
}

Polynomial polynomialComposition(Ring& target,const Polynomial& p,const std::vector<Polynomial>& arguments) {
    auto result=target.zero();
    for(const auto& [powers,coefficient]:p) {
        auto monomial=target.constant(coefficient);
        for(std::size_t j=0;j<arguments.size();++j)
            if(powers[j])monomial=target.multiply(monomial,target.power(arguments[j],powers[j]));
        target.addScaled(result,monomial,{},1);
    }
    return result;
}

Json polynomialFlow(Ring& ring,const Json& request) {
    const auto n=ring.ids.size();
    const auto parameters=request.at("chart").get<std::vector<std::string>>();
    const auto m=parameters.size();
    if(n<2||n>6||m<1||m>=n||request.at("entries").size()!=n||request.at("embedding").size()!=n||
       request.at("projection").size()!=m)
        throw Error(1,"Use 2..6 ambient coordinates, a lower-dimensional chart and exact embedding and projection columns.");
    Ring chart(ring.context,{{"variables",parameters},{"order","lex"}});
    const auto field=ring.polynomials(request.at("entries")), embedding=chart.polynomials(request.at("embedding")),
               projection=ring.polynomials(request.at("projection"));
    differential_operator::requireExact(ring);
    std::vector<Polynomial> restricted,equations,residuals;
    for(const auto& value:field)restricted.push_back(polynomialComposition(chart,value,embedding));
    bool inverse=true;
    for(std::size_t j=0;j<m;++j) {
        auto composed=polynomialComposition(chart,projection[j],embedding);
        Monomial coordinate{};
        coordinate[j]=1;
        chart.addTerm(composed,coordinate,-1);
        inverse=inverse&&composed.empty();
        auto flow=chart.zero();
        for(std::size_t i=0;i<n;++i)
            chart.addScaled(flow,chart.multiply(polynomialComposition(chart,ring.derivative(projection[j],i),embedding),
                restricted[i]),{},1);
        equations.push_back(std::move(flow));
    }
    for(std::size_t i=0;i<n;++i) {
        auto residual=restricted[i];
        chart.addScaled(residual,lieDerivative(chart,embedding[i],equations),{},-1);
        residuals.push_back(std::move(residual));
    }
    const bool invariant=std::ranges::all_of(residuals,[](const auto& value){return value.empty();});
    auto report=inverse&&invariant?result(chart,equations,"algebraic_certificate_verified","polynomial_chart_with_polynomial_left_inverse"):
        status("exact_residual_checked","polynomial_chart_with_polynomial_left_inverse");
    report["outcome"]=!inverse?"projection_not_left_inverse":!invariant?"not_invariant":"verified";
    report["inverse_verified"]=inverse?1:0;
    report["invariance_verified"]=invariant?1:0;
    report["tangency"]={{"entries",chart.sources(residuals)},{"rows",n},{"columns",1}};
    return report;
}

Json timeSymmetries(Ring& ring,const Json& request) {
    const auto stateCount=ring.ids.size()-1;
    const auto width=ring.ids.size();
    const auto degreeLimit=request.value("degree",2u);
    if(stateCount<1||stateCount>5||degreeLimit>3||request.at("entries").size()!=stateCount)
        throw Error(1,"Polynomial point symmetry search uses 1..5 states and total degree 0..3.");
    const auto rhs=ring.polynomials(request.at("entries"));
    const bool rational=request.contains("denominator");
    const auto divisor=rational?ring.polynomial(request.at("denominator")):ring.constant(1);
    if(divisor.empty())throw Error(1,"A rational symmetry ansatz needs a nonzero polynomial denominator.");
    differential_operator::requireExact(ring);
    std::vector<Polynomial> evolution{ring.constant(1)};
    evolution.insert(evolution.end(),rhs.begin(),rhs.end());
    auto powers=ansatz(ring,degreeLimit);
    powers.insert(powers.begin(),Monomial{});
    const auto columns=width*powers.size();
    if(columns>512)throw Error(7,"The time-dependent point symmetry ansatz exceeds 512 coefficients.");

    const auto divisorRate=lieDerivative(ring,divisor,evolution);
    const auto clearedDerivative=[&](const Polynomial& numerator) {
        auto result=ring.multiply(divisor,lieDerivative(ring,numerator,evolution));
        ring.addScaled(result,ring.multiply(numerator,divisorRate),{},-1);
        return result;
    };
    const auto residual=[&](const auto& generator) {
        std::vector<Polynomial> equations;
        const auto timeRate=clearedDerivative(generator[0]);
        for(std::size_t i=0;i<stateCount;++i) {
            auto value=clearedDerivative(generator[i+1]);
            ring.addScaled(value,ring.multiply(divisor,lieDerivative(ring,rhs[i],generator)),{},-1);
            ring.addScaled(value,ring.multiply(rhs[i],timeRate),{},-1);
            equations.push_back(std::move(value));
        }
        return equations;
    };
    std::map<std::pair<std::size_t,Monomial>,std::vector<Rational>> equations;
    for(std::size_t i=0;i<columns;++i) {
        std::vector<Polynomial> generator(width,ring.zero());
        ring.addTerm(generator[i/powers.size()],powers[i%powers.size()],1);
        const auto image=residual(generator);
        for(std::size_t j=0;j<image.size();++j)
            for(const auto& [powersInResidual,weight]:image[j]) {
                auto& row=equations.try_emplace({j,powersInResidual},columns,0).first->second;
                if(equations.size()*columns>196608)
                    throw Error(7,"The exact point symmetry coefficient system exceeds 196608 entries.");
                row[i]=weight;
            }
    }
    ExactRows rows;
    for(auto& [key,row]:equations) {
        (void)key;
        rows.push_back(std::move(row));
    }
    const auto kernel=exactKernel(ring,std::move(rows),columns);
    std::vector<Polynomial> basis;
    for(const auto& vector:kernel.basis) {
        std::vector<Polynomial> generator(width,ring.zero());
        for(std::size_t i=0;i<columns;++i)ring.addTerm(generator[i/powers.size()],powers[i%powers.size()],vector[i]);
        if(std::ranges::any_of(residual(generator),[](const auto& value){return !value.empty();}))
            throw Error(4,"A point symmetry failed exact prolongation verification.");
        basis.insert(basis.end(),generator.begin(),generator.end());
    }
    auto report=result(ring,basis,"algebraic_certificate_verified",rational?
        "rational_point_symmetries_with_declared_denominator":"polynomial_point_symmetries_through_declared_degree");
    if(rational) {
        const auto denominator=ring.source(divisor);
        auto entries=Json::array();
        for(const auto& polynomial:basis)entries.push_back("("+ring.source(polynomial)+")/("+denominator+")");
        report["entries"]=std::move(entries);
        report["denominator"]=denominator;
        report["conditions"]=Json::array({{{"relation","nonzero"},{"expression",denominator}}});
    }
    report["rows"]=kernel.basis.size();
    report["columns"]=width;
    report["basis_dimension"]=kernel.basis.size();
    report["degree"]=degreeLimit;
    report["determining_rank"]=kernel.rank;
    return report;
}

Json integrability(Ring& ring,const Json& request) {
    const auto rhs=ring.polynomials(request.at("entries"));
    const auto limit=request.value("degree",2u);
    differential_operator::requireExact(ring);
    if(rhs.size()<2||rhs.size()>5||rhs.size()!=ring.ids.size())
        throw Error(1,"The first-integral rank certificate needs an autonomous polynomial field in 2..5 states.");
    const auto search=firstIntegrals(ring,rhs,limit);
    const auto integrals=ring.polynomials(search.at("entries"),512);
    std::vector<std::vector<Polynomial>> gradients;
    for(const auto& integral:integrals) {
        auto& gradient=gradients.emplace_back();
        for(std::size_t j=0;j<ring.ids.size();++j)gradient.push_back(ring.derivative(integral,j));
    }
    std::vector<std::size_t> originalRows(integrals.size());
    std::iota(originalRows.begin(),originalRows.end(),0);
    std::vector<Polynomial> independent;
    auto pivot=ring.constant(1);
    const auto n=ring.ids.size();
    for(std::size_t j=0;j<n&&independent.size()<gradients.size();++j) {
        const auto rank=independent.size();
        const auto first=std::ranges::find_if(gradients.begin()+rank,gradients.end(),
            [=](const auto& row){return !row[j].empty();});
        if(first==gradients.end())continue;
        const auto row=static_cast<std::size_t>(first-gradients.begin());
        std::swap(originalRows[row],originalRows[rank]);
        std::iter_swap(gradients.begin()+rank,first);
        independent.push_back(integrals[originalRows[rank]]);
        const auto selected=gradients[rank][j];
        for(std::size_t i=rank+1;i<gradients.size();++i) {
            for(std::size_t k=j+1;k<n;++k) {
                auto next=ring.multiply(selected,gradients[i][k]);
                ring.addScaled(next,ring.multiply(gradients[i][j],gradients[rank][k]),{},-1);
                gradients[i][k]=ring.exactQuotient(std::move(next),pivot);
            }
            gradients[i][j]=ring.zero();
        }
        pivot=selected;
    }
    const bool stationary=std::ranges::all_of(rhs,[](const auto& p){return p.empty();});
    const bool complete=stationary?independent.size()==n:independent.size()==n-1;
    auto report=result(ring,independent,"algebraic_certificate_verified","polynomial_first_integral_rank_on_a_Zariski_open_set");
    report["degree"]=limit;
    report["basis_dimension"]=integrals.size();
    report["generic_functional_rank"]=independent.size();
    report["full_local_reduction"]=complete?1:0;
    report["nonzero_rank_minor"]=ring.source(pivot);
    return report;
}

Json integralLevel(Ring& ring,const Json& request) {
    const auto n=ring.ids.size();
    const auto coordinate=request.value("coordinate",std::size_t{0});
    const auto dynamics=ring.polynomials(request.at("entries"));
    const auto integral=ring.polynomial(request.at("integral"));
    const auto levelPolynomial=ring.polynomial(request.at("level"));
    if(!constantPolynomial(levelPolynomial))throw Error(1,"The leaf level must be a rational constant.");
    const auto level=constantCoefficient(levelPolynomial);
    differential_operator::requireExact(ring);
    if(n<2||n>6||dynamics.size()!=n||coordinate<1||coordinate>n)
        throw Error(1,"Supply an autonomous field in 2..6 states and the one-based elimination coordinate.");
    const auto index=coordinate-1;
    const auto invariant=lieDerivative(ring,integral,dynamics);
    if(!invariant.empty()) {
        auto report=status("nonzero_residual","regular_graph_chart_of_an_exact_first_integral");
        report["outcome"]="not_a_first_integral";
        report["tangency_residual"]=ring.source(invariant);
        return report;
    }
    auto slope=ring.zero(),constant=ring.zero();
    for(const auto& [powers,coefficient]:integral) {
        auto rest=powers;
        rest[index]=0;
        if(powers[index]>1)throw Error(1,"The selected coordinate must occur at most linearly in the integral.");
        ring.addTerm(powers[index]==1?slope:constant,rest,coefficient);
    }
    if(slope.empty())throw Error(1,"The selected coordinate must occur with a nonzero polynomial coefficient.");
    auto numerator=ring.constant(level);
    ring.addScaled(numerator,constant,{},-1);
    ParameterField field{ring};
    const auto graph=field.fromFraction(canonicalRationalFunction(ring,{numerator,slope}));
    const auto substitute=[&](const Polynomial& polynomial) {
        RationalFunction value;
        for(const auto& [powers,coefficient]:polynomial) {
            auto remaining=powers;
            remaining[index]=0;
            auto monomial=ring.zero();
            ring.addTerm(monomial,remaining,coefficient);
            const auto exponent=powers[index];
            auto term=field.fromFraction({std::move(monomial),ring.constant(1)});
            for(unsigned i=0;i<exponent;++i)term=field.multiply(term,graph);
            value=field.add(value,term);
        }
        return value;
    };
    std::vector<RationalFunction> restricted;
    for(const auto& component:dynamics)restricted.push_back(substitute(component));
    const auto asFunction=[&](const Polynomial& p) { return field.fromFraction({p,ring.constant(1)}); };
    RationalFunction liftResidual=field.multiply(asFunction(slope),restricted[index]);
    for(std::size_t i=0;i<n;++i) {
        if(i==index)continue;
        auto graphResidual=field.add(asFunction(ring.derivative(constant,i)),
            field.multiply(asFunction(ring.derivative(slope,i)),graph));
        liftResidual=field.add(liftResidual,field.multiply(std::move(graphResidual),restricted[i]));
    }
    if(liftResidual!=RationalFunction{}||substitute(integral)!=RationalFunction{level,{}})
        throw Error(4,"Exact integral-level reduction failed its graph or velocity identity.");
    auto entries=Json::array();
    for(std::size_t i=0;i<n;++i)
        if(i!=index)entries.push_back(field.source(restricted[i]));
    auto report=status("algebraic_certificate_verified","regular_graph_chart_of_an_exact_first_integral");
    report["outcome"]="verified";
    report["entries"]=std::move(entries);
    report["rows"]=n-1;
    report["columns"]=1;
    report["variables"]=ring.ids;
    report["coordinate"]=coordinate;
    report["level_graph"]=field.source(graph);
    report["tangency_residual"]="0";
    report["conditions"]=Json::array({{{"relation","nonzero"},{"expression",ring.source(slope)}}});
    return report;
}
} // namespace differential_flow_search
