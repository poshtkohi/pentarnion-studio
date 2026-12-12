namespace operator_factorization {
using Operator=std::vector<Polynomial>;

struct RightDivision {
    Operator quotient,remainder;
};

RightDivision divideRight(Ring& ring,const Operator& left,const Operator& right) {
    using namespace differential_operator;
    if(operatorOrder(right)<0||!constantPolynomial(right.back()))
        throw Error(1,"Polynomial right division requires a nonzero constant leading coefficient on the divisor.");
    auto remainder=left;
    const Rational inverse=Rational(1)/constantCoefficient(right.back());
    Operator quotient(left.size()>=right.size()?left.size()-right.size()+1:1,ring.zero());
    while(operatorOrder(remainder)>=operatorOrder(right)) {
        const auto shift=remainder.size()-right.size();
        ring.addScaled(quotient[shift],remainder.back(),{},inverse);
        Operator term(shift+1,ring.zero());
        term.back()=quotient[shift];
        const auto product=leibniz(ring,term,right);
        for(std::size_t i=0;i<product.size();++i)ring.addScaled(remainder[i],product[i],{},-1);
        trim(remainder);
        if(operatorOrder(remainder)>=static_cast<int>(product.size()-1))
            throw Error(4,"Exact right division did not cancel its leading derivative.");
    }
    trim(quotient);
    auto check=leibniz(ring,quotient,right);
    check.resize(std::max(check.size(),remainder.size()),ring.zero());
    for(std::size_t i=0;i<remainder.size();++i)ring.addScaled(check[i],remainder[i],{},1);
    trim(check);
    if(check!=left)throw Error(4,"Right division failed exact ordered recomposition.");
    return {std::move(quotient),std::move(remainder)};
}

std::vector<PolynomialFactor> checkedFactors(Ring& ring,const Polynomial& p) {
    const auto normalized=ring.monic(p);
    requireBoundedFactorInput(ring,normalized,1,16);
    auto factors=factorWithFlint(ring,normalized,false,16);
    auto product=ring.constant(1);
    for(const auto& factor:factors)product=ring.multiply(product,ring.power(factor.value,factor.multiplicity));
    if(product!=normalized)throw Error(4,"Operator candidate factorization failed exact recomposition.");
    return factors;
}

Operator fromSymbol(Ring& ring,const Polynomial& symbol) {
    Operator out(symbol.rbegin()->first[0]+1,ring.zero());
    for(const auto& [powers,coefficient]:symbol)out[powers[0]]=ring.constant(coefficient);
    return out;
}

std::optional<Operator> discoverRight(Ring& ring,const Operator& left,unsigned maximumDegree) {
    using namespace differential_operator;
    if(operatorOrder(left)<2)return {};
    if(std::ranges::all_of(left,constantPolynomial)) {
        auto symbol=ring.zero();
        for(std::size_t i=0;i<left.size();++i) {
            Monomial powers{};
            powers[0]=static_cast<std::uint8_t>(i);
            ring.addTerm(symbol,powers,constantCoefficient(left[i]));
        }
        for(const auto& factor:checkedFactors(ring,symbol))
            if(factor.value.rbegin()->first[0]<left.size()-1)return fromSymbol(ring,factor.value);
        return {};
    }
    for(unsigned d=0;d<=maximumDegree;++d) {
        unsigned height=0;
        for(std::size_t i=0;i<left.size();++i)
            if(!left[i].empty())height=std::max(height,left[i].rbegin()->first[0]+d*static_cast<unsigned>(i));
        auto leading=ring.zero();
        for(std::size_t i=0;i<left.size();++i) {
            if(left[i].empty()||left[i].rbegin()->first[0]+d*i!=height)continue;
            Monomial powers{};
            powers[0]=static_cast<std::uint8_t>(i);
            ring.addTerm(leading,powers,left[i].rbegin()->second);
        }
        std::vector<Rational> slopes;
        if(d==0)slopes.emplace_back(0);
        if(!constantPolynomial(leading))
            for(const auto& factor:checkedFactors(ring,leading))
                if(factor.value.rbegin()->first[0]==1) {
                    const Rational slope=-constantCoefficient(factor.value)/factor.value.rbegin()->second;
                    if(slope!=0)slopes.emplace_back(slope);
                }
        for(const auto& slope:slopes) {
            auto value=ring.zero();
            Monomial exponent{};
            exponent[0]=static_cast<std::uint8_t>(d);
            ring.addTerm(value,exponent,-slope);
            Operator trial{std::move(value),ring.constant(1)};
            if(operatorOrder(divideRight(ring,left,trial).remainder)<0)return trial;
        }
    }
    return {};
}

Json column(Ring& ring,const Operator& op) {
    return {{"entries",ring.sources(op)},{"rows",op.size()},{"columns",1}};
}

Json compute(Ring& ring,const Json& request) {
    using namespace differential_operator;
    if(ring.ids.size()!=1)throw Error(1,"Operator factorization requires one declared real coordinate.");
    const auto left=readOperator(ring,request.at("entries"));
    requireExact(ring);
    if(operatorOrder(left)<1)throw Error(1,"Supply an operator of positive order.");
    const bool supplied=request.contains("right");
    const auto degree=request.value("degree",2u);
    if(degree>4)throw Error(1,"Automatic monomial logarithmic derivatives support degree 0..4.");
    const std::string_view coverage=supplied?"polynomial_right_division_constant_leading_divisor":
        "rational_constant_coefficients_or_monomial_log_derivatives";
    const auto right=supplied?std::optional{readOperator(ring,request.at("right"))}:discoverRight(ring,left,degree);
    requireExact(ring);
    if(!right) {
        auto report=status("no_match",coverage);
        report["outcome"]="no_factor_in_declared_family";
        report["left_order"]=operatorOrder(left);
        return report;
    }
    if(operatorOrder(*right)<1)throw Error(1,"A right factor candidate must have positive order.");
    const auto division=divideRight(ring,left,*right);
    auto report=result(ring,division.quotient,"algebraic_certificate_verified",coverage);
    const bool divided=operatorOrder(division.remainder)<0;
    report["outcome"]=divided?"exact_factor":"nonzero_remainder";
    report["left_order"]=operatorOrder(left);
    report["right_order"]=operatorOrder(*right);
    report["result_order"]=operatorOrder(division.quotient);
    report["right_factor"]=column(ring,*right);
    report["remainder"]=column(ring,division.remainder);
    return report;
}

struct ShiftedOperator {
    std::size_t side,power;
    Operator coefficients;
};

Json commonLeftMultiple(Ring& ring,const Operator& left,const Operator& right) {
    using namespace differential_operator;
    using differential_closure::Row;
    const int m=operatorOrder(left),n=operatorOrder(right);
    if(m<1||n<1||m+n>static_cast<int>(maximumOrder))
        throw Error(1,"A common left multiple needs positive orders with sum at most sixteen.");
    const auto width=static_cast<std::size_t>(m+n+1);
    ParameterField field{ring};
    std::vector<ShiftedOperator> operators;
    std::vector<std::size_t> pivots;
    std::vector<Row> basis,relations;
    auto leftShift=left,rightShift=right;
    for(int order=std::min(m,n);order<=m+n;++order) {
        for(std::size_t side=0;side<2;++side) {
            const int initial=side==0?m:n;
            if(order<initial)continue;
            auto& shifted=side==0?leftShift:rightShift;
            const auto power=static_cast<std::size_t>(order-initial);
            operators.push_back({side,power,shifted});
            shifted=multiplyByDerivative(ring,shifted);
            Row row(width),relation(width+1);
            relation[operators.size()-1]=RationalFunction{1,{}};
            const auto& original=operators.back().coefficients;
            for(std::size_t j=0;j<original.size();++j)
                row[j]=field.fromFraction({original[j],ring.constant(1)});
            for(std::size_t j=0;j<pivots.size();++j) {
                const auto scale=row[pivots[j]];
                differential_closure::subtractScaled(field,row,basis[j],scale);
                differential_closure::subtractScaled(field,relation,relations[j],scale);
            }
            const auto first=std::ranges::find_if(row,[](const auto& entry){return entry!=RationalFunction{};});
            if(first!=row.end()) {
                const auto pivot=field.toFraction(*first);
                const auto inverse=field.fromFraction(canonicalRationalFunction(ring,{pivot.denominator,pivot.numerator}));
                pivots.push_back(static_cast<std::size_t>(first-row.begin()));
                for(auto& entry:row)entry=field.multiply(entry,inverse);
                for(auto& entry:relation)entry=field.multiply(entry,inverse);
                basis.push_back(std::move(row));
                relations.push_back(std::move(relation));
                continue;
            }
            relation.resize(operators.size());
            const auto integral=differential_closure::polynomialRelation(field,relation);
            Operator multipliers[2]{
                Operator(static_cast<std::size_t>(order-m+1),ring.zero()),
                Operator(static_cast<std::size_t>(order-n+1),ring.zero())};
            for(std::size_t j=0;j<integral.size();++j)
                ring.addScaled(multipliers[operators[j].side][operators[j].power],integral[j],{},
                    operators[j].side==0?1:-1);
            trim(multipliers[0]);
            trim(multipliers[1]);
            auto common=leibniz(ring,multipliers[0],left),check=leibniz(ring,multipliers[1],right);
            trim(common);
            trim(check);
            if(common!=check||operatorOrder(common)!=order)
                throw Error(4,"The common left multiple failed exact minimal-order recomposition.");
            const Rational inverse=Rational(1)/common.back().rbegin()->second;
            for(auto* op:{&common,&multipliers[0],&multipliers[1]})
                for(auto& entry:*op) {
                    auto scaled=ring.zero();
                    ring.addScaled(scaled,entry,{},inverse);
                    entry=std::move(scaled);
                }
            auto report=result(ring,common,"algebraic_certificate_verified","least_order_common_left_multiple_over_Q_of_x");
            report["left_order"]=m;
            report["right_order"]=n;
            report["result_order"]=order;
            report["coefficient_order"]="ascending_derivative_order";
            report["verification_method"]="rational_dependency_and_ordered_recomposition";
            report["closure"]="common_left_multiple";
            report["left_multiplier"]=column(ring,multipliers[0]);
            report["right_multiplier"]=column(ring,multipliers[1]);
            return report;
        }
    }
    throw Error(4,"The common left multiple violated the operator order sum bound.");
}
} // namespace operator_factorization
