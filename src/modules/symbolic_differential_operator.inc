namespace differential_operator {
constexpr std::size_t maximumOrder=16;

void requireExact(Ring& ring) {
    if(ring.context.complex()||ring.context.approximate()||!ring.context.conditions().empty())
        throw Error(1,"Differential operators require unguarded exact real rational polynomials.");
}

int operatorOrder(const std::vector<Polynomial>& coefficients) {
    return coefficients.back().empty()?-1:static_cast<int>(coefficients.size()-1);
}

void trim(std::vector<Polynomial>& coefficients) {
    while(coefficients.size()>1&&coefficients.back().empty())coefficients.pop_back();
}

std::vector<Polynomial> readOperator(Ring& ring,const Json& input) {
    if(!input.is_array()||input.empty())
        throw Error(1,"Supply a nonempty differential coefficient column.");
    if(input.size()>maximumOrder+1)
        throw Error(7,"Differential coefficient columns support at most order sixteen.");
    auto coefficients=ring.polynomials(input,maximumOrder+1);
    trim(coefficients);
    return coefficients;
}

std::vector<Polynomial> leibniz(Ring& ring,const std::vector<Polynomial>& left,
                               const std::vector<Polynomial>& right) {
    std::vector<Polynomial> composed(left.size()+right.size()-1,ring.zero());
    for(std::size_t i=0;i<left.size();++i) {
        if(left[i].empty())continue;
        for(std::size_t j=0;j<right.size();++j) {
            auto derivative=right[j];
            unsigned choose=1;
            for(std::size_t k=0;k<=i&&!derivative.empty();++k) {
                ring.addScaled(composed[i+j-k],ring.multiply(left[i],derivative),{},Rational(choose));
                if(k<i) {
                    derivative=ring.derivative(derivative,0);
                    choose=choose*static_cast<unsigned>(i-k)/static_cast<unsigned>(k+1);
                }
            }
        }
    }
    return composed;
}

std::vector<Polynomial> multiplyByDerivative(Ring& ring,const std::vector<Polynomial>& coefficients) {
    std::vector<Polynomial> next(coefficients.size()+1,ring.zero());
    for(std::size_t j=0;j<coefficients.size();++j) {
        ring.addScaled(next[j],ring.derivative(coefficients[j],0),{},1);
        ring.addScaled(next[j+1],coefficients[j],{},1);
    }
    return next;
}

Json compose(Ring& ring,const std::vector<Polynomial>& left,const std::vector<Polynomial>& right) {
    if(left.size()+right.size()-2>maximumOrder)
        throw Error(7,"Differential operator composition supports combined order at most sixteen.");
    auto answer=leibniz(ring,left,right);
    auto rightDerivative=right;
    std::vector<Polynomial> witness(answer.size(),ring.zero());
    for(std::size_t i=0;i<left.size();++i) {
        for(std::size_t j=0;j<rightDerivative.size();++j)
            ring.addScaled(witness[j],ring.multiply(left[i],rightDerivative[j]),{},1);
        if(i+1<left.size())rightDerivative=multiplyByDerivative(ring,rightDerivative);
    }
    if(answer!=witness)
        throw Error(4,"The differential composition disagrees with the exact derivative recurrence.");
    trim(answer);
    auto report=result(ring,answer,"algebraic_certificate_verified");
    report["left_order"]=operatorOrder(left);
    report["right_order"]=operatorOrder(right);
    report["result_order"]=operatorOrder(answer);
    report["coefficient_order"]="ascending_derivative_order";
    report["verification_method"]="leibniz_and_weyl_recurrence";
    return report;
}

Json adjoint(Ring& ring,const Json& request) {
    if(ring.ids.size()!=1)
        throw Error(1,"A formal adjoint needs one declared real coordinate.");
    const auto input=readOperator(ring,request.at("entries"));
    requireExact(ring);
    std::vector<Polynomial> answer(input.size(),ring.zero()),witness=answer;
    for(std::size_t k=0;k<input.size();++k) {
        if(input[k].empty())continue;
        const Rational sign=k%2?-1:1;
        // (-D)^k times multiplication by a_k, with D written on the right.
        std::vector<Polynomial> multiplication{input[k]};
        for(std::size_t j=0;j<k;++j)multiplication=multiplyByDerivative(ring,multiplication);
        for(std::size_t j=0;j<multiplication.size();++j)
            ring.addScaled(answer[j],multiplication[j],{},sign);

        std::vector<Polynomial> derivative(k+1,ring.zero());
        derivative[k]=ring.constant(sign);
        const auto term=leibniz(ring,derivative,{input[k]});
        for(std::size_t j=0;j<term.size();++j)ring.addScaled(witness[j],term[j],{},1);
    }
    if(answer!=witness)throw Error(4,"The formal adjoint disagrees with the exact Leibniz expansion.");
    trim(answer);
    auto report=result(ring,answer,"algebraic_certificate_verified","formal_real_polynomial_adjoint");
    report["left_order"]=operatorOrder(input);
    report["result_order"]=operatorOrder(answer);
    report["self_adjoint"]=answer==input?1:0;
    report["coefficient_order"]="ascending_derivative_order";
    report["verification_method"]="leibniz_and_weyl_recurrence";
    return report;
}

Json apply(Ring& ring,const std::vector<Polynomial>& coefficients,const Polynomial& argument) {
    auto derivative=argument, answer=ring.zero();
    for(std::size_t i=0;i<coefficients.size()&&!derivative.empty();++i) {
        ring.addScaled(answer,ring.multiply(coefficients[i],derivative),{},1);
        if(i+1<coefficients.size())derivative=ring.derivative(derivative,0);
    }

    auto witness=ring.zero();
    for(const auto& [monomial,value]:argument) {
        auto exponent=monomial;
        auto factor=value;
        for(std::size_t i=0;i<coefficients.size();++i) {
            ring.addScaled(witness,coefficients[i],exponent,factor);
            if(exponent[0]==0)break;
            factor*=exponent[0];
            --exponent[0];
        }
    }
    if(answer!=witness)
        throw Error(4,"Differential operator application disagrees with its exact monomial action.");
    auto report=result(ring,{answer},"algebraic_certificate_verified");
    report["left_order"]=operatorOrder(coefficients);
    report["verification_method"]="polynomial_derivatives_and_monomial_action";
    return report;
}

Json compute(Ring& ring,const Json& request,bool composition) {
    if(ring.ids.size()!=1)
        throw Error(1,"Differential operators need one declared real coordinate.");
    const auto& input=request.at("entries");
    const auto* option=composition?"right":"argument";
    if(!request.contains(option))
        throw Error(1,"The differential operator option is missing.");
    const auto conditions=request.find("conditions");
    if(conditions!=request.end()&&!conditions->empty())
        throw Error(1,"Differential operator inputs cannot have source-domain guards.");
    const auto left=readOperator(ring,input);
    if(composition) {
        const auto right=readOperator(ring,request.at(option));
        requireExact(ring);
        return compose(ring,left,right);
    }
    const auto argument=ring.polynomial(request.at(option));
    requireExact(ring);
    return apply(ring,left,argument);
}
} // namespace differential_operator
