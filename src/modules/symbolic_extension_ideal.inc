namespace polynomial_field {
template<class Ring>
GroebnerResult<Poly> reducedBasis(Ring& ring,const std::vector<Poly>& inputs) {
    const auto initial=groebner(ring,inputs);
    std::vector<std::size_t> keep;
    for(std::size_t i=0;i<initial.generators.size();++i) {
        const auto& lead=initial.generators[i].rbegin()->first;
        bool redundant=false;
        for(std::size_t j=0;j<initial.generators.size();++j) {
            if(j==i)continue;
            ring.context.tick();
            const auto& other=initial.generators[j].rbegin()->first;
            if(divides(other,lead)&&(other!=lead||j<i)) {
                redundant=true;
                break;
            }
        }
        if(!redundant)keep.push_back(i);
    }
    std::sort(keep.begin(),keep.end(),[&](std::size_t a,std::size_t b) {
        return initial.generators[a].key_comp()(initial.generators[a].rbegin()->first,
                                                initial.generators[b].rbegin()->first);
    });

    GroebnerResult<Poly> result;
    for(const auto selected:keep) {
        std::vector<Poly> divisors;
        std::vector<std::size_t> indices;
        for(const auto position:keep) {
            if(position==selected)continue;
            divisors.push_back(initial.generators[position]);
            indices.push_back(position);
        }
        auto reduction=ring.divide(initial.generators[selected],divisors);
        auto certificate=initial.certificates[selected];
        if(reduction.remainder.empty()||reduction.remainder.rbegin()->second!=ring.one())
            throw Error(4,"Reducing a minimal leading basis element lost its monic pivot.");
        for(std::size_t divisor=0;divisor<divisors.size();++divisor) {
            if(reduction.quotients[divisor].empty())continue;
            for(std::size_t row=0;row<inputs.size();++row) {
                const auto product=ring.multiply(initial.certificates[indices[divisor]][row],reduction.quotients[divisor]);
                ring.addScaled(certificate[row],product,{},-1);
            }
        }
        verifyCombination(ring,reduction.remainder,ring.zero(),inputs,certificate);
        result.generators.push_back(std::move(reduction.remainder));
        result.certificates.push_back(std::move(certificate));
    }
    for(const auto& input:inputs) {
        const auto reduction=ring.divide(input,result.generators);
        if(!reduction.remainder.empty())
            throw Error(4,"An input ideal generator did not reduce to zero.");
        verifyCombination(ring,input,reduction.remainder,result.generators,reduction.quotients);
    }
    for(std::size_t i=0;i<result.generators.size();++i) {
        const auto& pivot=result.generators[i];
        for(std::size_t j=0;j<result.generators.size();++j) {
            if(i==j)continue;
            const auto& other=result.generators[j];
            for(const auto& term:pivot) {
                ring.context.tick();
                if(divides(other.rbegin()->first,term.first))
                    throw Error(4,"A reduced coefficient-field basis still contains a reducible term.");
            }
            if(j<i)continue;
            const auto lcm=lcmMonomial(pivot.rbegin()->first,other.rbegin()->first);
            auto pair=ring.zero();
            ring.addScaled(pair,pivot,quotientMonomial(lcm,pivot.rbegin()->first),1);
            ring.addScaled(pair,other,quotientMonomial(lcm,other.rbegin()->first),-1);
            const auto reduction=ring.divide(pair,result.generators);
            if(!reduction.remainder.empty())
                throw Error(4,"A coefficient-field S-pair did not reduce to zero.");
            verifyCombination(ring,pair,reduction.remainder,result.generators,reduction.quotients);
        }
    }
    return result;
}

template<class Ring>
void squareFree(Ring& ring,Poly input,unsigned scale,std::vector<std::pair<Poly,unsigned>>& output) {
    if(Ring::isConstant(input))return;
    auto common=ring.gcd(input,ring.derivative(input));
    auto remaining=ring.exactQuotient(input,common);
    for(unsigned multiplicity=1;!Ring::isConstant(remaining);++multiplicity) {
        ring.context.tick();
        auto next=ring.gcd(remaining,common);
        auto factor=ring.exactQuotient(remaining,next);
        if(!Ring::isConstant(factor))output.emplace_back(std::move(factor),multiplicity*scale);
        common=ring.exactQuotient(common,next);
        remaining=std::move(next);
    }
    if(!Ring::isConstant(common)) {
        if(ring.characteristic()==0)throw Error(4,"Square-free decomposition left an inseparable factor in characteristic zero.");
        squareFree(ring,ring.frobeniusRoot(common),scale*static_cast<unsigned>(ring.characteristic()),output);
    }
}

template<class Ring>
Number resultant(Ring& ring,Poly a,Poly b) {
    if(a.empty()||b.empty())return {};
    auto value=ring.one();
    while(!b.empty()) {
        ring.context.tick();
        const auto m=degree(a.rbegin()->first),n=degree(b.rbegin()->first);
        const auto leading=b.rbegin()->second;
        if(n==0)return ring.product(value,ring.scalarPower(leading,m));
        const auto reduction=ring.divide(a,{b});
        verifyCombination(ring,a,reduction.remainder,{b},reduction.quotients);
        if(reduction.remainder.empty())return {};
        const auto r=degree(reduction.remainder.rbegin()->first);
        value=ring.product(value,ring.scalarPower(leading,m-r));
        if((m*n)%2!=0)value=ring.negate(value);
        a=std::move(b);
        b=reduction.remainder;
    }
    return value;
}

template<class Ring>
std::pair<Poly,std::vector<Poly>> gcdCertificate(Ring& ring,const std::vector<Poly>& inputs) {
    auto left=inputs[0],right=inputs[1];
    std::vector<Poly> leftWitness{ring.constant(ring.one()),ring.zero()};
    std::vector<Poly> rightWitness{ring.zero(),ring.constant(ring.one())};
    while(!right.empty()) {
        auto division=ring.divide(std::move(left),{right});
        for(std::size_t i=0;i<leftWitness.size();++i) {
            const auto term=ring.multiply(rightWitness[i],division.quotients.front());
            ring.addScaled(leftWitness[i],term,{},-1);
        }
        std::swap(leftWitness,rightWitness);
        left=std::move(right);
        right=std::move(division.remainder);
    }
    if(!left.empty()) {
        const auto inverse=ring.reciprocal(left.rbegin()->second);
        for(auto& witness:leftWitness) {
            auto monic=ring.zero();
            ring.addScaled(monic,witness,{},inverse);
            witness=std::move(monic);
        }
        left=ring.monic(left);
    }
    verifyCombination(ring,left,ring.zero(),inputs,leftWitness);
    return {std::move(left),std::move(leftWitness)};
}

template<class Ring>
void polynomialPairOperation(Ring& ring,const std::vector<Poly>& input,std::string_view mode,Json& report) {
    if(mode=="squarefree"||mode=="factor") {
        if(input.size()!=1||input.front().empty())
            throw Error(1,"Factorization requires one nonzero univariate polynomial.");
        const auto unit=input.front().rbegin()->second;
        std::vector<std::pair<Poly,unsigned>> factors;
        if(mode=="factor")factors=ring.irreducibleFactors(input.front());
        else squareFree(ring,ring.monic(input.front()),1,factors);
        std::sort(factors.begin(),factors.end(),[](const auto& a,const auto& b){
            if(a.second!=b.second)return a.second<b.second;
            return std::lexicographical_compare(a.first.begin(),a.first.end(),b.first.begin(),b.first.end(),
                [](const auto& left,const auto& right) {
                    if(left.first!=right.first)return left.first<right.first;
                    return left.second.coefficients<right.second.coefficients;
                });
        });
        auto combined=ring.constant(unit);
        std::vector<Poly> values;
        Json multiplicities=Json::array();
        for(auto& [factor,multiplicity]:factors) {
            if(!Ring::isConstant(ring.gcd(factor,ring.derivative(factor))))
                throw Error(4,"A coefficient-field factor failed its square-free check.");
            for(const auto& previous:values)
                if(!Ring::isConstant(ring.gcd(factor,previous)))
                    throw Error(4,"Two square-free factors were not relatively prime.");
            combined=ring.multiply(combined,ring.power(factor,multiplicity));
            multiplicities.push_back(multiplicity);
            values.push_back(std::move(factor));
        }
        if(combined!=input.front())
            throw Error(4,"Square-free factors did not reconstruct the input exactly.");
        report["entries"]=ring.sources(values);
        report["rows"]=values.size();
        report["multiplicities"]=std::move(multiplicities);
        report["unit"]=ring.source(ring.constant(unit));
        return;
    }
    if(input.size()!=2)throw Error(1,"Give two univariate polynomials for GCD or resultant.");
    Poly result=ring.zero();
    if(mode=="gcd") {
        auto [divisor,witness]=gcdCertificate(ring,input);
        result=std::move(divisor);
        report["bezout_coefficients"]=ring.sources(witness);
        if(!result.empty()) {
            (void)ring.exactQuotient(input[0],result);
            (void)ring.exactQuotient(input[1],result);
        }
    } else result=ring.constant(resultant(ring,input[0],input[1]));
    report["entries"]=ring.sources({result});
    report["rows"]=1;
}

template<class Coefficients>
Json execute(ScalarContext& context,Coefficients& field,const Json& request,const std::string& generator) {
    const auto mode=request.value("mode",std::string("groebner"));
    const auto order=parseOrder(request);
    const auto variables=request.at("parameters").get<std::vector<std::string>>();
    const bool saturate=mode=="saturate",intersection=mode=="intersection",eliminate=mode=="eliminate";
    const bool normal=mode=="normal_form";
    const bool unary=mode=="gcd"||mode=="squarefree"||mode=="resultant"||mode=="factor";
    if(!unary&&!saturate&&!intersection&&!eliminate&&!normal&&mode!="groebner")
        throw Error(1,"Unknown coefficient-field polynomial or ideal operation.");
    if(variables.empty()||(unary&&variables.size()!=1))
        throw Error(1,"Use one variable for GCD, factorization or resultant.");
    if((saturate||intersection||eliminate)&&order!=Order::lex)
        throw Error(1,"Elimination, intersection and saturation require lexicographic order.");
    std::size_t discard=0;
    auto allVariables=variables;
    if(saturate||intersection) {
        // Parse original inputs in a ring without the auxiliary variable.
        // The fresh symbol exists only while computing the elimination ideal.
        if(variables.size()>=maxVariables)
            throw Error(7,"Saturation and intersection support at most seven input variables.");
        std::string auxiliary="penta_field_elimination";
        while(auxiliary==generator||std::ranges::find(allVariables,auxiliary)!=allVariables.end())
            auxiliary+="_";
        allVariables.insert(allVariables.begin(),std::move(auxiliary));
        discard=1;
    } else if(eliminate) {
        discard=request.at("eliminate_count").get<std::size_t>();
        if(discard>=variables.size()||discard==0)
            throw Error(1,"Eliminate a nonempty proper prefix of the declared variables.");
    }

    Ring inputRing(context,field,order,generator,variables);
    auto inputs=inputRing.entries(request.at("entries"),16);
    std::vector<Poly> query,other;
    Poly saturator=inputRing.zero();
    if(normal)query=inputRing.entries(request.at("query"),16);
    if(intersection)other=inputRing.entries(request.at("other"),16);
    if(saturate)saturator=inputRing.read(request.at("saturator"));
    Json report=field.metadata();
    report.update({{"execution","completed"},{"representation","field_polynomial_expressions"},
        {"verification","exact_polynomial_certificates_checked"},{"coverage","complete_for_declared_input"},
        {"evidence","exact_polynomial_certificates_checked"},{"columns",1},{"mode",mode},
        {"variables",variables},{"conditions",Json::array()},{"verified_input_conditions",inputRing.verifyConditions()},
        {"basis_count",0},{"membership_count",0}});
    if(unary) {
        polynomialPairOperation(inputRing,inputs,mode,report);
        return report;
    }

    Ring ring(context,field,order,generator,std::move(allVariables));
    if(saturate||intersection) {
        const auto lift=[&](const Poly& source) {
            auto poly=ring.zero();
            for(const auto& [from,coefficient]:source) {
                Monomial into{};
                std::copy_n(from.begin(),variables.size(),into.begin()+1);
                ring.addScaled(poly,ring.constant(coefficient),into,1);
            }
            return poly;
        };
        const auto t=ring.variable(0);
        auto complement=ring.constant(ring.one());
        ring.addScaled(complement,t,{},-1);
        for(auto& input:inputs) {
            auto original=lift(input);
            input=intersection?ring.multiply(t,original):std::move(original);
        }
        if(saturate) {
            auto constraint=ring.constant(ring.one());
            ring.addScaled(constraint,ring.multiply(t,lift(saturator)),{},-1);
            inputs.push_back(std::move(constraint));
        } else {
            for(const auto& polynomial:other)inputs.push_back(ring.multiply(complement,lift(polynomial)));
        }
    }

    auto basis=reducedBasis(ring,inputs);
    std::vector<Poly> retained;
    auto certificates=Json::array();
    for(std::size_t i=0;i<basis.generators.size();++i) {
        const bool retainedAxes=std::ranges::all_of(basis.generators[i],[&](const auto& term) {
            return std::all_of(term.first.begin(),term.first.begin()+static_cast<std::ptrdiff_t>(discard),
                               [](auto exponent){return exponent==0;});
        });
        if(!retainedAxes)continue;
        retained.push_back(basis.generators[i]);
        certificates.push_back(ring.sources(basis.certificates[i]));
    }
    report["basis_count"]=retained.size();
    report["combination_certificates"]=std::move(certificates);
    report["certificate_generators"]=ring.sources(inputs);
    if(eliminate)
        report["variables"]=std::vector<std::string>(variables.begin()+static_cast<std::ptrdiff_t>(discard),variables.end());
    if(!normal) {
        report["entries"]=ring.sources(retained);
        report["rows"]=retained.size();
        return report;
    }
    report["basis"]={{"entries",ring.sources(retained)},{"rows",retained.size()},{"columns",1}};
    auto membership=Json::array(),divisions=Json::array();
    std::vector<Poly> values;
    for(const auto& polynomial:query) {
        auto division=ring.divide(polynomial,retained);
        verifyCombination(ring,polynomial,division.remainder,retained,division.quotients);
        membership.push_back(division.remainder.empty());
        if(division.remainder.empty())report["membership_count"]=report.at("membership_count").get<std::size_t>()+1;
        divisions.push_back(ring.sources(division.quotients));
        values.push_back(std::move(division.remainder));
    }
    report["members"]=std::move(membership);
    report["division_certificates"]=std::move(divisions);
    report["entries"]=ring.sources(values);
    report["rows"]=values.size();
    return report;
}

} // namespace polynomial_field
