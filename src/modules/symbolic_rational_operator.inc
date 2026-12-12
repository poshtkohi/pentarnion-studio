// Exact differential operators over Q(x), with coefficients on the left of D.
namespace rational_operator {
using RF=RationalFunction;
using Column=std::vector<RF>;

void trim(Column& op) {
    while(op.size()>1&&op.back()==RF{})op.pop_back();
}

int order(const Column& op) {
    return op.back()==RF{}?-1:static_cast<int>(op.size()-1);
}

void requireDomain(Ring& ring) {
    if(ring.ids.size()!=1||ring.context.complex()||ring.context.approximate())
        throw Error(1,"Rational differential operators require one real coordinate and exact rational coefficients.");
    for(const auto& guard:ring.context.conditions()) {
        if(guard.relation!="nonzero")
            throw Error(1,"Rational differential operators accept nonzero domain guards.");
        if(ring.fraction(expressionGraph(ring.context,guard.expression)).numerator.empty())
            throw Error(2,"A source domain is excluded by an identically zero condition.");
    }
}

Column read(ParameterField& field,const Json& inputs) {
    if(!inputs.is_array()||inputs.empty())
        throw Error(1,"Supply a nonempty differential coefficient column.");
    if(inputs.size()>differential_operator::maximumOrder+1)
        throw Error(7,"Rational differential coefficient columns support at most order sixteen.");
    Column values;
    for(const auto& input:inputs)values.push_back(field.fromFraction(readRationalFunction(field.ring,input)));
    requireDomain(field.ring);
    trim(values);
    return values;
}

RF inverse(ParameterField& field,const RF& value) {
    if(value==RF{})throw Error(4,"Unexpected zero leading rational coefficient.");
    const auto parts=field.toFraction(value);
    return field.fromFraction(canonicalRationalFunction(field.ring,{parts.denominator,parts.numerator}));
}

Column differentiateLeft(ParameterField& field,const Column& op) {
    Column next(op.size()+1);
    for(std::size_t j=0;j<op.size();++j) {
        next[j]=field.add(next[j],metric_geometry::derivative(field,op[j],0));
        next[j+1]=op[j];
    }
    trim(next);
    return next;
}

void addScaled(ParameterField& field,Column& sum,const Column& op,const RF& scalar) {
    if(scalar==RF{})return;
    if(sum.size()<op.size())sum.resize(op.size());
    for(std::size_t i=0;i<op.size();++i)
        sum[i]=field.add(sum[i],field.multiply(scalar,op[i]));
}

Column compose(ParameterField& field,const Column& left,const Column& right) {
    Column result(1),shifted=right;
    for(std::size_t i=0;i<left.size();++i) {
        addScaled(field,result,shifted,left[i]);
        if(i+1<left.size())shifted=differentiateLeft(field,shifted);
    }
    trim(result);
    return result;
}

struct Division {
    Column quotient,remainder;
};

Division divideRight(ParameterField& field,const Column& input,const Column& divisor) {
    const auto divisorOrder=order(divisor);
    if(divisorOrder<0)throw Error(1,"The right divisor must be a nonzero operator.");
    auto remainder=input;
    const auto highest=std::max(0,order(input)-divisorOrder);
    Column quotient(static_cast<std::size_t>(highest+1));
    if(order(input)<divisorOrder)return {std::move(quotient),std::move(remainder)};
    std::vector<Column> shifts{divisor};
    for(int k=1;k<=highest;++k)shifts.push_back(differentiateLeft(field,shifts.back()));
    const auto leadingInverse=inverse(field,divisor.back());
    while(order(remainder)>=divisorOrder) {
        const auto shift=static_cast<std::size_t>(order(remainder)-divisorOrder);
        quotient[shift]=field.multiply(remainder.back(),leadingInverse);
        addScaled(field,remainder,shifts[shift],field.negate(quotient[shift]));
        trim(remainder);
        if(order(remainder)>=static_cast<int>(shift)+divisorOrder)
            throw Error(4,"The leading rational right-division term did not cancel.");
    }
    trim(quotient);
    auto check=compose(field,quotient,divisor);
    addScaled(field,check,remainder,RF{1,{}});
    trim(check);
    if(check!=input)throw Error(4,"Right division failed exact ordered recomposition over Q(x).");
    return {std::move(quotient),std::move(remainder)};
}

Polynomial applyToPolynomial(Ring& ring,const std::vector<Polynomial>& op,Polynomial input) {
    auto value=ring.zero();
    for(const auto& coeff:op) {
        if(input.empty())break;
        ring.addScaled(value,ring.multiply(coeff,input),{},Rational(1));
        input=ring.derivative(input,0);
    }
    return value;
}

std::optional<RF> findRationalSolution(ParameterField& field,const Column& input,
                                      const Polynomial& denominator,unsigned degree) {
    auto& ring=field.ring;
    const auto inverseDenominator=inverse(field,field.fromFraction({denominator,ring.constant(1)}));
    // Gauge by multiplication with 1/s so the polynomial numerator system
    // has one fixed set of cleared coefficients for all its monomials.
    const auto gauged=differential_closure::polynomialRelation(field,compose(field,input,{inverseDenominator}));
    std::map<Monomial,std::vector<Rational>> coefficientRows;
    for(unsigned i=0;i<=degree;++i) {
        auto monomial=ring.zero();
        Monomial power{};
        power[0]=static_cast<std::uint8_t>(i);
        ring.addTerm(monomial,power,1);
        for(const auto& [powers,value]:applyToPolynomial(ring,gauged,std::move(monomial)))
            coefficientRows.try_emplace(powers,degree+1).first->second[i]=value;
    }
    ExactRows rows;
    for(auto& [powers,row]:coefficientRows) {
        (void)powers;
        rows.push_back(std::move(row));
    }
    const auto kernel=exactKernel(ring,std::move(rows),degree+1);
    if(kernel.basis.empty())return {};
    auto numerator=ring.zero();
    for(unsigned i=0;i<=degree;++i) {
        Monomial power{};
        power[0]=static_cast<std::uint8_t>(i);
        ring.addTerm(numerator,power,kernel.basis.front()[i]);
    }
    if(numerator.empty()||!applyToPolynomial(ring,gauged,numerator).empty())
        throw Error(4,"The rational solution candidate failed exact residual verification.");
    return field.fromFraction(canonicalRationalFunction(ring,{numerator,denominator}));
}

std::string render(ParameterField& field,const RF& coefficient) {
    const auto parts=field.toFraction(coefficient);
    field.ring.context.condition("nonzero",field.ring.expression(parts.denominator));
    return field.source(coefficient);
}

Json column(ParameterField& field,const Column& op) {
    Json entries=Json::array();
    for(const auto& coefficient:op)entries.push_back(render(field,coefficient));
    return {{"entries",std::move(entries)},{"rows",op.size()},{"columns",1}};
}

void recordGuards(Ring& ring,Json& report,std::initializer_list<const char*> certificates) {
    auto guards=Json::array();
    for(const auto& condition:ring.context.conditions())
        guards.push_back({{"relation",condition.relation},{"expression",ring.context.source(condition.expression)}});
    for(const auto* key:certificates)if(report.contains(key))report[key]["conditions"]=guards;
    report["conditions"]=std::move(guards);
}

#include "symbolic_exterior_operator_factor.inc"
#include "symbolic_fuchsian_rank_one_factor.inc"
#include "symbolic_fuchsian_algebraic_rank_one.inc"
#include "symbolic_fuchsian_exterior_factor.inc"

Json factor(Ring& ring,const Json& request) {
    if(request.value("search",std::string{})=="fuchsian_algebraic_rank_one")return fuchsian_algebraic::compute(ring,request);
    if(const auto method=request.value("search",std::string{});method=="fuchsian_exterior"||method=="fuchsian_algebraic_exterior")
        return fuchsian_exterior::compute(ring,request);
    if(request.value("search",std::string{})=="fuchsian_rank_one")return fuchsian_factor::compute(ring,request);
    if(request.value("search",std::string{})=="exterior_power")return exterior_factor::compute(ring,request);
    requireDomain(ring);
    ParameterField field{ring};
    const auto input=read(field,request.at("entries"));
    if(order(input)<1)throw Error(1,"Supply an operator of positive order.");
    const bool supplied=request.contains("right");
    const auto degree=request.value("degree",6u);
    if(degree>16)throw Error(1,"The rational solution numerator degree must be in 0..16.");
    const std::string_view coverage=supplied?"right_division_over_Q_of_x":"fixed_denominator_rational_solutions";
    Column divisor;
    std::optional<RF> witness;
    if(supplied)divisor=read(field,request.at("right"));
    else {
        if(request.value("search",std::string{})!="rational_solution")
            throw Error(1,"Request rational_solution search or supply a right divisor.");
        const auto denominator=request.contains("denominator")?
            ring.polynomial(request.at("denominator")):ring.constant(1);
        if(denominator.empty())throw Error(1,"The rational solution denominator must be nonzero.");
        if(denominator.rbegin()->first[0]>8)
            throw Error(7,"The rational solution denominator degree exceeds eight.");
        witness=findRationalSolution(field,input,denominator,degree);
        if(witness) {
            const auto rate=metric_geometry::derivative(field,*witness,0);
            const auto logarithmicDerivative=field.multiply(rate,inverse(field,*witness));
            divisor={field.negate(logarithmicDerivative),RF{1,{}}};
        }
    }
    if(divisor.empty()) {
        auto report=status("no_match",coverage);
        report["outcome"]="no_factor_in_declared_family";
        report["left_order"]=order(input);
        return report;
    }
    if(order(divisor)<1)throw Error(1,"A right factor candidate must have positive order.");
    const auto division=divideRight(field,input,divisor);
    const bool divided=order(division.remainder)<0;
    if(witness&&!divided)throw Error(4,"The solution logarithmic derivative failed ordered factor recomposition.");
    auto report=status("algebraic_certificate_verified",coverage);
    report.update(column(field,division.quotient));
    report["coefficient_domain"]="rational_function_field";
    report["outcome"]=divided?"exact_factor":"nonzero_remainder";
    report["left_order"]=order(input);
    report["right_order"]=order(divisor);
    report["result_order"]=order(division.quotient);
    report["right_factor"]=column(field,divisor);
    report["remainder"]=column(field,division.remainder);
    if(witness)report["solution_witness"]=render(field,*witness);
    recordGuards(ring,report,{"right_factor","remainder"});
    if(witness)report["solution_witness_conditions"]=report["conditions"];
    return report;
}

Json commonRightDivisor(Ring& ring,const Json& request) {
    requireDomain(ring);
    ParameterField field{ring};
    const auto inputLeft=read(field,request.at("entries")),inputRight=read(field,request.at("right"));
    auto left=inputLeft,right=inputRight;
    if(order(left)<0&&order(right)<0)throw Error(1,"A common right divisor requires a nonzero input operator.");
    const Column identity{RF{1,{}}},zero(1);
    Column leftA=identity,leftB=zero,rightA=zero,rightB=identity;
    while(order(right)>=0) {
        auto divided=divideRight(field,left,right);
        auto difference=[&](Column a,const Column& b) {
            addScaled(field,a,compose(field,divided.quotient,b),RF{-1,{}});
            trim(a);
            return a;
        };
        auto nextA=difference(leftA,rightA),nextB=difference(leftB,rightB);
        left=std::move(right);
        right=std::move(divided.remainder);
        leftA=std::move(rightA);
        leftB=std::move(rightB);
        rightA=std::move(nextA);
        rightB=std::move(nextB);
    }
    const auto leadingInverse=inverse(field,left.back());
    for(auto* op:{&left,&leftA,&leftB})
        for(auto& coefficient:*op)coefficient=field.multiply(leadingInverse,coefficient);
    auto bezout=compose(field,leftA,inputLeft);
    addScaled(field,bezout,compose(field,leftB,inputRight),RF{1,{}});
    trim(bezout);
    const auto a=divideRight(field,inputLeft,left),b=divideRight(field,inputRight,left);
    if(bezout!=left||order(a.remainder)>=0||order(b.remainder)>=0)
        throw Error(4,"The monic common right factor failed its Euclidean Bezout certificate.");
    auto report=status("algebraic_certificate_verified","monic_greatest_common_right_divisor_over_Q_of_x");
    report.update(column(field,left));
    report["coefficient_domain"]="rational_function_field";
    report["left_order"]=order(inputLeft);
    report["right_order"]=order(inputRight);
    report["result_order"]=order(left);
    report["coefficient_order"]="ascending_derivative_order";
    report["verification_method"]="ordered_divisions_and_left_bezout_identity";
    report["closure"]="greatest_common_right_divisor";
    report["left_multiplier"]=column(field,a.quotient);
    report["right_multiplier"]=column(field,b.quotient);
    report["left_bezout"]=column(field,leftA);
    report["right_bezout"]=column(field,leftB);
    recordGuards(ring,report,{"left_multiplier","right_multiplier","left_bezout","right_bezout"});
    return report;
}
} // namespace rational_operator
