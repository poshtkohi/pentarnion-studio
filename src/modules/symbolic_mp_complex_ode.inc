// Exact expression lowering to paired real coordinates, followed by the MPFR ODE kernel.
#if defined(PENTA_HAVE_MPC) && defined(PENTA_HAVE_MPFR)
namespace {

struct ComplexOdeParts {
    Expr real;
    Expr imaginary;
};

class ComplexOdeLowering {
public:
    explicit ComplexOdeLowering(ScalarContext& target) : target_(target),zero_(target.integer(0)) {}

    void bind(std::string_view name,ComplexOdeParts parts) {
        if(!variables_.emplace(std::string(name),std::move(parts)).second)
            throw Error(1,"Complex multiprecision clock, states and parameter names must be distinct.");
    }

    ComplexOdeParts convert(const Expr& expression) {
        target_.tick();
        if(const auto found=cache_.find(expression.get());found!=cache_.end())return found->second;
        auto pair=convertNew(expression);
        cache_.emplace(expression.get(),pair);
        return pair;
    }

    Expr realValue(const Expr& expression) {
        auto result=convert(expression);
        if(!target_.isZero(result.imaginary))
            throw Error(1,"Complex multiprecision ODE sample times and tolerances must be real.");
        return result.real;
    }

    void copyGuard(const Condition& guard) {
        const auto parts=convert(guard.expression);
        if(guard.relation=="nonzero")target_.condition("nonzero",squaredMagnitude(parts));
        else if(guard.relation=="branch")requirePrincipalBranch(parts);
        else if((guard.relation=="positive"||guard.relation=="nonnegative")&&target_.isZero(parts.imaginary))
            target_.condition(guard.relation,parts.real);
        else throw Error(1,"The complex ODE route cannot lower this sign guard.");
    }

private:
    ComplexOdeParts convertNew(const Expr& expression) {
        switch(expression->kind) {
        case Kind::rational:return {target_.rational(expression->value.str()),zero_};
        case Kind::approximate:return {target_.approximate(expression->approximation),zero_};
        case Kind::point:return {target_.point(expression->significand,expression->exponent,expression->bits),zero_};
        case Kind::pi:return {target_.pi(),zero_};
        case Kind::imaginary:return {zero_,target_.integer(1)};
        case Kind::variable: {
            const auto found=variables_.find(expression->name);
            if(found==variables_.end())throw Error(1,"Missing complex multiprecision ODE parameter: "+expression->name);
            return found->second;
        }
        case Kind::sum: {
            ComplexOdeParts result{zero_,zero_};
            for(const auto& child:expression->children) {
                auto addend=convert(child);
                result={target_.add(result.real,addend.real),target_.add(result.imaginary,addend.imaginary)};
            }
            return result;
        }
        case Kind::product: {
            ComplexOdeParts result{target_.integer(1),zero_};
            for(const auto& child:expression->children)result=product(result,convert(child));
            return result;
        }
        case Kind::power:return power(convert(expression->children.front()),expression->exponent);
        case Kind::function:
            if(expression->children.size()==1)return function(expression->name,convert(expression->children.front()));
        }
        throw Error(1,"Unsupported complex multiprecision ODE expression.");
    }

    ComplexOdeParts combine(const ComplexOdeParts& a,const ComplexOdeParts& b,bool subtract=false) {
        if(subtract)return {target_.sub(a.real,b.real),target_.sub(a.imaginary,b.imaginary)};
        return {target_.add(a.real,b.real),target_.add(a.imaginary,b.imaginary)};
    }

    ComplexOdeParts multiplyByI(const ComplexOdeParts& value) {
        return {target_.neg(value.imaginary),value.real};
    }

    ComplexOdeParts multiplyByMinusI(const ComplexOdeParts& value) {
        return {value.imaginary,target_.neg(value.real)};
    }

    ComplexOdeParts product(const ComplexOdeParts& a,const ComplexOdeParts& b) {
        return {target_.sub(target_.mul(a.real,b.real),target_.mul(a.imaginary,b.imaginary)),
                target_.add(target_.mul(a.real,b.imaginary),target_.mul(a.imaginary,b.real))};
    }

    Expr squaredMagnitude(const ComplexOdeParts& a) {
        return target_.add(target_.pow(a.real,2),target_.pow(a.imaginary,2));
    }

    void requirePrincipalBranch(const ComplexOdeParts& value) {
        // Outside the closed negative real ray if y != 0 or x > 0.
        // This form avoids subtracting two nearly equal moduli near the cut.
        const auto positiveReal=target_.add(value.real,target_.function("abs",{value.real}));
        target_.condition("positive",target_.add(target_.pow(value.imaginary,2),target_.pow(positiveReal,2)));
    }

    ComplexOdeParts principalLog(const ComplexOdeParts& value) {
        requirePrincipalBranch(value);
        const auto modulus=target_.function("hypot",{value.real,value.imaginary});
        return {target_.function("log",{modulus}),
                target_.function("atan2",{value.imaginary,value.real})};
    }

    ComplexOdeParts reciprocal(const ComplexOdeParts& a) {
        const auto denominator=squaredMagnitude(a);
        return {target_.div(a.real,denominator),target_.div(target_.neg(a.imaginary),denominator)};
    }

    ComplexOdeParts power(ComplexOdeParts a,int exponent) {
        const unsigned magnitude=exponent<0?static_cast<unsigned>(-exponent):static_cast<unsigned>(exponent);
        ComplexOdeParts output{target_.integer(1),zero_};
        for(unsigned remaining=magnitude;remaining;remaining>>=1) {
            if(remaining&1)output=product(output,a);
            if(remaining>1)a=product(a,a);
        }
        return exponent<0?reciprocal(output):output;
    }

    ComplexOdeParts function(std::string_view name,const ComplexOdeParts& value) {
        if(name=="conj")return {value.real,target_.neg(value.imaginary)};
        if(name=="realpart")return {value.real,zero_};
        if(name=="imagpart")return {value.imaginary,zero_};
        if(name=="abs")return {target_.function("hypot",{value.real,value.imaginary}),zero_};
        if(name=="arg") {
            requirePrincipalBranch(value);
            return {target_.function("atan2",{value.imaginary,value.real}),zero_};
        }
        if(name=="log")return principalLog(value);
        if(name=="log10") {
            const auto logarithm=principalLog(value);
            const auto scale=target_.function("log",{target_.integer(10)});
            return {target_.div(logarithm.real,scale),target_.div(logarithm.imaginary,scale)};
        }
        if(name=="sqrt") {
            const auto logarithm=principalLog(value);
            const auto two=target_.integer(2);
            return function("exp",{target_.div(logarithm.real,two),target_.div(logarithm.imaginary,two)});
        }
        const auto unary=[&](std::string_view operation,const Expr& input){
            return target_.function(operation,{input});
        };
        if(name=="exp") {
            auto exponential=unary("exp",value.real);
            return {target_.mul(exponential,unary("cos",value.imaginary)),
                    target_.mul(exponential,unary("sin",value.imaginary))};
        }
        if(name=="sin"||name=="cos") {
            auto sine=unary("sin",value.real);
            auto cosine=unary("cos",value.real);
            auto sinh=unary("sinh",value.imaginary);
            auto cosh=unary("cosh",value.imaginary);
            if(name=="sin")return {target_.mul(sine,cosh),target_.mul(cosine,sinh)};
            return {target_.mul(cosine,cosh),target_.neg(target_.mul(sine,sinh))};
        }
        if(name=="sinh"||name=="cosh") {
            auto sine=unary("sin",value.imaginary);
            auto cosine=unary("cos",value.imaginary);
            auto sinh=unary("sinh",value.real);
            auto cosh=unary("cosh",value.real);
            if(name=="sinh")return {target_.mul(sinh,cosine),target_.mul(cosh,sine)};
            return {target_.mul(cosh,cosine),target_.mul(sinh,sine)};
        }
        // Factor the radicals before taking their roots. This retains each
        // inverse function's own cuts instead of imposing a cut on 1 - z*z.
        const ComplexOdeParts one{target_.integer(1),zero_};
        if(name=="asin"||name=="acos") {
            const auto root=product(function("sqrt",combine(one,value,true)),
                                    function("sqrt",combine(one,value)));
            if(name=="asin")
                return multiplyByMinusI(principalLog(combine(root,multiplyByI(value))));
            return multiplyByMinusI(principalLog(combine(value,multiplyByI(root))));
        }
        if(name=="acosh") {
            const auto root=product(function("sqrt",combine(value,one)),
                                    function("sqrt",combine(value,one,true)));
            return principalLog(combine(value,root));
        }
        if(name=="atanh") {
            const auto logarithms=combine(principalLog(combine(one,value)),
                                         principalLog(combine(one,value,true)),true);
            const auto two=target_.integer(2);
            return {target_.div(logarithms.real,two),target_.div(logarithms.imaginary,two)};
        }
        if(name=="atan"||name=="asinh")
            return multiplyByMinusI(function(name=="atan"?"atanh":"asin",multiplyByI(value)));

        static constexpr std::pair<std::string_view,std::string_view> reciprocals[]{
            {"sec","cos"},{"csc","sin"},{"sech","cosh"},{"csch","sinh"}};
        for(const auto& [nameOfReciprocal,denominator]:reciprocals)
            if(name==nameOfReciprocal)return reciprocal(function(denominator,value));
        static constexpr std::tuple<std::string_view,std::string_view,std::string_view> quotients[]{
            {"tan","sin","cos"},{"cot","cos","sin"},{"tanh","sinh","cosh"},{"coth","cosh","sinh"}};
        for(const auto& [nameOfQuotient,numerator,denominator]:quotients)
            if(name==nameOfQuotient)return product(function(numerator,value),reciprocal(function(denominator,value)));
        throw Error(1,"Unsupported complex multiprecision ODE function: "+std::string(name));
    }

    ScalarContext& target_;
    Expr zero_;
    std::map<std::string,ComplexOdeParts> variables_;
    std::unordered_map<const Node*,ComplexOdeParts> cache_;
};

} // namespace
#endif

nlohmann::json ScalarContext::integrateMpComplexOde(const std::vector<Expr>& rhs,
    const std::vector<std::string>& states,std::string_view time,
    const std::vector<Expr>& initial,const std::vector<Expr>& sampleTimes,
    const Expr& absoluteTolerance,const Expr& relativeTolerance,
    const Substitutions& parameters,unsigned digits,std::size_t maximumSteps,bool tangent,std::string_view method,const Matrix& mass,
    std::size_t fixedImaginaryTail) {
#if defined(PENTA_HAVE_MPC) && defined(PENTA_HAVE_MPFR)
    using Json=nlohmann::json;
    const auto n=states.size();
    if(!complex()||n<1||n>8||rhs.size()!=n||initial.size()!=n||fixedImaginaryTail>n)
        throw Error(1,"Complex multiprecision integration requires 1 to 8 matching complex states and initial values.");

    ScalarContext real(false,[this](std::size_t amount){tick(amount);},approximate());
    ComplexOdeLowering lowering(real);
    const auto clock=real.variable("mpc_clock");
    lowering.bind(variable(time)->name,{clock,real.integer(0)});
    const auto requireClosed=[&](const Expr& expression) {
        if(!symbols(expression).empty())
            throw Error(1,"Complex multiprecision ODE initial values, times, tolerances and parameters must be closed.");
    };
    std::vector<std::string> realStates;
    for(std::size_t i=0;i<n;++i) {
        const auto suffix=std::to_string(i+1);
        const auto re=real.variable("mpc_real_"+suffix);
        const auto im=real.variable("mpc_imag_"+suffix);
        auto imag=im;
        if(i>=n-fixedImaginaryTail) {
            // Only real parameter directions are varied. Keep the other
            // coordinate fixed for lowering, including originally real guards.
            requireClosed(initial[i]);
            imag=lowering.convert(initial[i]).imaginary;
        }
        lowering.bind(variable(states[i])->name,{re,imag});
        realStates.push_back(re->name);
        realStates.push_back(im->name);
    }
    for(const auto& [id,binding]:parameters) {
        requireClosed(binding);
        lowering.bind(variable(id)->name,lowering.convert(binding));
    }

    std::vector<Expr> realInitial,realRhs,realTimes;
    for(const auto& expression:initial) {
        requireClosed(expression);
        auto parts=lowering.convert(expression);
        realInitial.push_back(parts.real);
        realInitial.push_back(parts.imaginary);
    }
    for(const auto& expression:sampleTimes) {
        requireClosed(expression);
        realTimes.push_back(lowering.realValue(expression));
    }
    requireClosed(absoluteTolerance);
    requireClosed(relativeTolerance);
    const auto atol=lowering.realValue(absoluteTolerance),rtol=lowering.realValue(relativeTolerance);

    for(const auto& equation:rhs) {
        auto parts=lowering.convert(equation);
        realRhs.push_back(parts.real);
        realRhs.push_back(parts.imaginary);
    }
    Matrix realMass;
    if(!mass.empty()) {
        if(mass.size()!=n||std::ranges::any_of(mass,[n](const auto& row){return row.size()!=n;}))
            throw Error(1,"The complex ODE mass matrix must be square in the ordered complex coordinates.");
        realMass.assign(2*n,std::vector<Expr>(2*n));
        for(std::size_t row=0;row<n;++row)
            for(std::size_t column=0;column<n;++column) {
                const auto& entry=mass[row][column];
                const auto dependencies=symbols(entry);
                if(!dependencies.empty()&&(dependencies.size()!=1||!dependencies.contains(variable(time)->name)))
                    throw Error(1,"Complex multiprecision ODE mass entries may depend only on the real clock.");
                const auto value=lowering.convert(entry);
                realMass[2*row][2*column]=value.real;
                realMass[2*row][2*column+1]=real.neg(value.imaginary);
                realMass[2*row+1][2*column]=value.imaginary;
                realMass[2*row+1][2*column+1]=value.real;
            }
    }
    auto guards=Json::array();
    for(const auto& condition:conditions()) {
        lowering.copyGuard(condition);
        guards.push_back({{"relation",condition.relation},{"expression",source(condition.expression)}});
    }

    auto result=real.integrateMpOde(realRhs,realStates,clock->name,realInitial,realTimes,atol,rtol,
        {},digits,maximumSteps,tangent,method,realMass);
    result["representation"]="mpc_trajectory";
    result["columns"]=n;
    result["tangent_dimension"]=2*n;
    result["tangent_coordinates"]="interleaved_real_imaginary";
    result["real_coordinate_provenance_conditions"]=std::move(result.at("provenance_conditions"));
    result["provenance_conditions"]=std::move(guards);
    auto realEntries=std::move(result.at("entries"));
    const auto unit=parse("I");
    auto packed=Json::array();
    for(std::size_t i=0;i<realEntries.size();i+=2)
        packed.push_back(source(combineComplexPoint(*this,parse(realEntries[i].get<std::string>()),
            parse(realEntries[i+1].get<std::string>()),unit)));
    result["entries"]=std::move(packed);
    result["text"]="Multiprecision complex integration returned "+std::to_string(result.at("rows").get<std::size_t>())+
        " of "+std::to_string(sampleTimes.size())+" requested samples.";
    return result;
#else
    (void)rhs;
    (void)states;
    (void)time;
    (void)initial;
    (void)sampleTimes;
    (void)absoluteTolerance;
    (void)relativeTolerance;
    (void)parameters;
    (void)digits;
    (void)maximumSteps;
    (void)tangent;
    (void)method;
    (void)mass;
    (void)fixedImaginaryTail;
    throw Error(4,"Complex multiprecision ODE integration requires optional MPFR and MPC backends.");
#endif
}
