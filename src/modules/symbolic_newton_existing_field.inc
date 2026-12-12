using FieldEquation=std::map<Monomial,Polynomial>;
using FieldSeries=std::vector<Polynomial>;

struct NewtonField {
    Ring& ring;
    const Polynomial& modulus;

    Polynomial reduce(Polynomial value) const {
        return modulus.empty()?std::move(value):ring.divide(std::move(value),{modulus}).remainder;
    }

    Polynomial multiply(const Polynomial& left,const Polynomial& right) const {
        return reduce(ring.multiply(left,right));
    }

    Polynomial reciprocal(const Polynomial& value) const {
        if(value.empty())throw Error(4,"A Newton edge inverse required a nonzero coefficient.");
        if(modulus.empty())return ring.constant(Rational(1)/constantCoefficient(value));
        const auto bezout=univariate_primary::extendedGcd(ring,value,modulus);
        if(bezout.common!=ring.constant(1))
            throw Error(4,"A simple algebraic Newton edge pivot was not invertible.");
        auto inverse=reduce(bezout.left);
        if(multiply(inverse,value)!=ring.constant(1))
            throw Error(4,"The algebraic Newton edge inverse did not verify.");
        return inverse;
    }

    Polynomial evaluate(const FieldSeries& polynomial,const Polynomial& point) const {
        auto result=ring.zero();
        for(auto term=polynomial.rbegin();term!=polynomial.rend();++term) {
            result=multiply(result,point);
            ring.addScaled(result,*term,{},1);
        }
        return result;
    }
};

unsigned highestPower(const FieldEquation& equation) {
    unsigned degree=0;
    for(const auto& [powers,coefficient]:equation) {
        (void)coefficient;
        degree=std::max(degree,static_cast<unsigned>(powers[1]));
    }
    return degree;
}

FieldSeries fieldEdge(const NewtonField& field,const FieldEquation& equation,
                      Scaling scaling,bool infinity,int minimum) {
    FieldSeries result(highestPower(equation)+1,field.ring.zero());
    for(const auto& [powers,coefficient]:equation)
        if(weight(powers,scaling,infinity)==minimum)
            field.ring.addScaled(result[powers[1]],coefficient,{},1);
    while(!result.empty()&&result.back().empty())result.pop_back();
    return result;
}

FieldSeries edgeDerivative(const NewtonField& field,const FieldSeries& edge) {
    FieldSeries result;
    for(std::size_t i=1;i<edge.size();++i) {
        auto& coefficient=result.emplace_back(field.ring.zero());
        field.ring.addScaled(coefficient,edge[i],{},Rational(i));
    }
    return result;
}

FieldEquation fieldShift(const NewtonField& field,const FieldEquation& equation,Scaling scaling,
                         bool infinity,int minimum,const Polynomial& root) {
    FieldSeries powers{field.ring.constant(1)};
    while(powers.size()<=highestPower(equation))
        powers.push_back(field.multiply(powers.back(),root));
    FieldEquation result;
    for(const auto& [monomial,coefficient]:equation) {
        const auto shifted=weight(monomial,scaling,infinity)-minimum;
        if(shifted>64)throw Error(7,"The refined algebraic Newton edge exceeds exponent 64.");
        Integer choose=1;
        for(unsigned j=0;j<=monomial[1];++j) {
            Monomial target{};
            target[0]=static_cast<std::uint8_t>(shifted);
            target[1]=static_cast<std::uint8_t>(j);
            auto& output=result.try_emplace(target,field.ring.zero()).first->second;
            field.ring.addScaled(output,field.multiply(coefficient,powers[monomial[1]-j]),{},Rational(choose));
            if(j<monomial[1])choose=choose*(monomial[1]-j)/(j+1);
        }
    }
    std::erase_if(result,[](const auto& term){return term.second.empty();});
    if(result.empty())throw Error(4,"A nonzero equation vanished under a Newton algebraic shift.");
    return result;
}

struct FieldRoots {
    std::vector<Polynomial> roots;
    std::size_t unresolved=0;
};

FieldRoots rationalRootsInField(const NewtonField& field,const FieldSeries& edge) {
    auto common=field.ring.zero();
    const auto d=degree(field.modulus.rbegin()->first);
    for(unsigned i=0;i<d;++i) {
        auto component=field.ring.zero();
        Monomial generatorPower{};
        generatorPower[0]=static_cast<std::uint8_t>(i);
        for(std::size_t j=0;j<edge.size();++j) {
            const auto entry=edge[j].find(generatorPower);
            if(entry==edge[j].end()) continue;
            Monomial rootPower{};
            rootPower[0]=static_cast<std::uint8_t>(j);
            field.ring.addTerm(component,rootPower,entry->second);
        }
        common=field.ring.gcd(std::move(common),std::move(component));
    }
    FieldRoots result;
    if(constantPolynomial(common))return result;
    const auto factors=factorWithFlint(field.ring,common,false,24);
    for(const auto& factor:factors) {
        if(degree(factor.value.rbegin()->first)!=1)continue;
        const auto leading=factor.value.rbegin()->second;
        const auto root=field.ring.constant(-constantCoefficient(factor.value)/leading);
        if(root.empty())continue;
        if(!field.evaluate(edge,root).empty())
            throw Error(4,"A rational root of the field-coordinate gcd did not satisfy the Newton edge.");
        result.roots.push_back(root);
    }
    return result;
}

FieldRoots rootsInField(Ring& curve,const NewtonField& field,const FieldSeries& edge,
                        const std::pair<Rational,Rational>& isolator) {
    if(edge.size()==2) {
        auto root=field.ring.zero();
        field.ring.addScaled(root,field.multiply(edge.front(),field.reciprocal(edge.back())),{},-1);
        if(root.empty())return {};
        if(!field.evaluate(edge,root).empty())throw Error(4,"A linear Newton edge root failed exact substitution.");
        return {{std::move(root)},0};
    }
    if(std::ranges::count_if(edge,[](const auto& p){return !p.empty();})==1)return {};
#ifdef PENTA_HAVE_FLINT
    namespace algebraic=feasibility::bivariate;
    const auto d=degree(field.modulus.rbegin()->first);
    if(d*(edge.size()-1)<=32) try {
        auto input=curve.zero(),modulus=curve.zero();
        for(const auto& [powers,coefficient]:field.modulus)
            curve.addTerm(modulus,powers,coefficient);
        for(std::size_t j=0;j<edge.size();++j)for(const auto& [powers,coefficient]:edge[j]) {
            auto monomial=powers;
            monomial[1]=static_cast<std::uint8_t>(j);
            curve.addTerm(input,monomial,coefficient);
        }
        const auto resultant=algebraic::resultantIn(curve,modulus,input,0);
        auto norm=field.ring.zero();
        for(const auto& [powers,coefficient]:resultant) {
            Monomial monomial{};
            monomial[0]=powers[1];
            field.ring.addTerm(norm,monomial,coefficient);
        }
        if(norm.empty())throw Error(4,"A nonzero algebraic Newton edge has identically zero field norm.");
        const auto generators=algebraic::realRoots(field.ring,field.modulus);
        const auto lower=algebraic::fromRational(isolator.first),upper=algebraic::fromRational(isolator.second);
        const auto g=std::ranges::find_if(generators,[&](const auto& candidate) {
            return qqbar_cmp_re(lower.value,candidate.value)<0&&qqbar_cmp_re(candidate.value,upper.value)<0;
        });
        if(g==generators.end())throw Error(4,"The exact field generator was not in its isolating interval.");
        FieldRoots result;
        for(const auto& candidate:algebraic::realRoots(field.ring,norm)) {
            if(qqbar_is_zero(candidate.value)||algebraic::signAt(curve,input,*g,candidate)!=0)continue;
            auto image=field.ring.zero();
            if(qqbar_is_rational(candidate.value))image=field.ring.constant(algebraic::toRational(candidate));
            else {
                const auto candidateDegree=qqbar_degree(candidate.value);
                if(d%candidateDegree) { ++result.unresolved; continue; }
                algebraic::RationalPolynomial representation;
                bool found=false;
                for(const slong precision:{128L,256L,512L}) {
                    curve.context.tick(static_cast<std::size_t>(d*d)*static_cast<std::size_t>(precision));
                    if(qqbar_express_in_field(representation.value,g->value,candidate.value,1024,0,precision)) {
                        found=true;
                        break;
                    }
                }
                if(!found) { ++result.unresolved; continue; }
                algebraic::ExactFraction coefficient;
                for(slong j=0;j<=fmpq_poly_degree(representation.value);++j) {
                    fmpq_poly_get_coeff_fmpq(coefficient.value,representation.value,j);
                    Monomial power{};
                    power[0]=static_cast<std::uint8_t>(j);
                    field.ring.addTerm(image,power,coefficient.rational());
                }
                image=field.reduce(std::move(image));
            }
            if(!field.evaluate(edge,image).empty())
                throw Error(4,"An embedded Newton edge root failed exact substitution in the number field.");
            result.roots.push_back(std::move(image));
        }
        return result;
    } catch(const algebraic::LocalLimit&) {
        // The rational locus can still be computed without materializing the field norm.
    }
#else
    (void)curve;
    (void)isolator;
#endif
    auto result=rationalRootsInField(field,edge);
    result.unresolved=1;
    return result;
}
