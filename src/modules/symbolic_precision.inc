// Included after the scalar DAG implementation. No process-wide precision defaults.
namespace {
constexpr unsigned maxPointBits = 4096;
constexpr unsigned maxPointDigits = 1000;
constexpr int maxPointExponent = 1000000;

#ifdef PENTA_HAVE_MPFR
constexpr auto rounding = MPFR_RNDN;

mpfr_rnd_t pointRounding(std::string_view mode) {
    if(mode=="nearest_even")return MPFR_RNDN;
    if(mode=="toward_zero")return MPFR_RNDZ;
    if(mode=="down")return MPFR_RNDD;
    if(mode=="up")return MPFR_RNDU;
    throw Error(1,"Use nearest_even, toward_zero, down, or up as the precision rounding policy.");
}

struct MpFloat {
    mpfr_t value;
    explicit MpFloat(unsigned bits) { mpfr_init2(value,bits); mpfr_set_zero(value,1); }
    MpFloat(MpFloat&& source) noexcept : MpFloat(2) { mpfr_swap(value,source.value); }
    MpFloat(const MpFloat&) = delete;
    ~MpFloat() { mpfr_clear(value); }
};

struct MpInteger {
    mpz_t value;
    MpInteger() { mpz_init(value); }
    ~MpInteger() { mpz_clear(value); }
};

struct MpRational {
    mpq_t value;
    explicit MpRational(const Rational& exact) {
        const auto numeratorText=numerator(exact).str();
        const auto denominatorText=denominator(exact).str();
        mpq_init(value);
        mpz_set_str(mpq_numref(value),numeratorText.c_str(),10);
        mpz_set_str(mpq_denref(value),denominatorText.c_str(),10);
    }
    ~MpRational() { mpq_clear(value); }
};

unsigned workingBits(unsigned digits) {
    if(digits<2 || digits>maxPointDigits)
        throw Error(1,"Working precision must be 2 to 1000 decimal digits.");
    // Integer upper bound for log2(10), with one additional rounding bit.
    return (digits*332193+99999)/100000+1;
}

void validatePoint(mpfr_srcptr value) {
    if(!mpfr_number_p(value))
        throw Error(2,"Multiple-precision operation is undefined or returned a nonfinite value.");
    if(!mpfr_zero_p(value) && std::abs(mpfr_get_exp(value))>maxPointExponent-4096)
        throw Error(7,"MPFR coefficient exceeds its binary exponent budget.");
}

MpFloat readPoint(const Node& node,unsigned bits,mpfr_rnd_t mode=rounding) {
    MpInteger integer;
    if(mpz_set_str(integer.value,node.significand.c_str(),10)!=0)
        throw Error(1,"Invalid stored MPFR significand.");
    MpFloat value(bits);
    mpfr_set_z_2exp(value.value,integer.value,node.exponent,mode);
    return value;
}

Expr storePoint(ScalarContext& context,mpfr_srcptr value) {
    validatePoint(value);
    const auto bits=static_cast<unsigned>(mpfr_get_prec(value));
    if(mpfr_zero_p(value)) return context.point("0",0,bits);
    MpInteger integer;
    const auto exponent=mpfr_get_z_2exp(integer.value,value);
    std::string buffer(mpz_sizeinbase(integer.value,10)+2,'\0');
    mpz_get_str(buffer.data(),10,integer.value);
    buffer.resize(buffer.find('\0'));
    return context.point(buffer,static_cast<int>(exponent),bits);
}

void pointFunction(std::string_view name,mpfr_ptr result,mpfr_srcptr a,mpfr_srcptr b,
                   mpfr_rnd_t mode=rounding) {
    if(name=="mpadd"){mpfr_add(result,a,b,mode);return;}
    if(name=="mpsub"){mpfr_sub(result,a,b,mode);return;}
    if(name=="mpmul"){mpfr_mul(result,a,b,mode);return;}
    if(name=="mpdiv"){mpfr_div(result,a,b,mode);return;}
    if(name=="mppow"){mpfr_pow(result,a,b,mode);return;}
    if(name=="atan2") { mpfr_atan2(result,a,b,mode); return; }
    if(name=="hypot") { mpfr_hypot(result,a,b,mode); return; }
    if(name=="arg") {
        if(mpfr_sgn(a)<0)mpfr_const_pi(result,mode);
        return;
    }
    if(name=="imagpart") return;
    if(name=="sign"){mpfr_set_si(result,mpfr_sgn(a),mode);return;}
    using Unary=int(*)(mpfr_ptr,mpfr_srcptr,mpfr_rnd_t);
    static constexpr std::pair<std::string_view,Unary> functions[]={
        {"sqrt",mpfr_sqrt},{"cbrt",mpfr_cbrt},{"exp",mpfr_exp},{"expm1",mpfr_expm1},
        {"log",mpfr_log},{"log10",mpfr_log10},{"log2",mpfr_log2},{"log1p",mpfr_log1p},
        {"sin",mpfr_sin},{"cos",mpfr_cos},{"tan",mpfr_tan},{"cot",mpfr_cot},
        {"sec",mpfr_sec},{"csc",mpfr_csc},{"asin",mpfr_asin},{"acos",mpfr_acos},
        {"atan",mpfr_atan},{"sinh",mpfr_sinh},{"cosh",mpfr_cosh},{"tanh",mpfr_tanh},
        {"sech",mpfr_sech},{"csch",mpfr_csch},{"coth",mpfr_coth},
        {"asinh",mpfr_asinh},{"acosh",mpfr_acosh},{"atanh",mpfr_atanh},
        {"abs",mpfr_abs},{"floor",mpfr_rint_floor},{"ceil",mpfr_rint_ceil},
        {"trunc",mpfr_rint_trunc},{"fix",mpfr_rint_trunc},{"round",mpfr_rint_round},{"erf",mpfr_erf},
        {"erfc",mpfr_erfc},{"conj",mpfr_set},{"realpart",mpfr_set}
    };
    const auto fn=std::find_if(std::begin(functions),std::end(functions),
        [name](const auto& entry){return entry.first==name;});
    if(fn==std::end(functions))
        throw Error(1,"This function has no MPFR implementation in Studio: "+std::string(name));
    fn->second(result,a,mode);
}
#endif

std::pair<std::string,unsigned> pointDisplay(const Node& node) {
    const auto digits=std::max(2u,(node.bits-2)*30103/100000+1);
#ifdef PENTA_HAVE_MPFR
    const auto value=readPoint(node,node.bits);
    std::string display(digits+32,'\0');
    const auto n=mpfr_snprintf(display.data(),display.size(),"%.*RNg",static_cast<int>(digits),value.value);
    if(n<0 || static_cast<std::size_t>(n)>=display.size())
        throw Error(4,"Unable to render the stored MPFR coefficient.");
    display.resize(static_cast<std::size_t>(n));
    return {std::move(display),digits};
#else
    return {node.key,digits};
#endif
}
}

int ScalarContext::comparePrecisionScalars(const Expr& left,const Expr& right) {
#ifdef PENTA_HAVE_MPFR
    const auto zero=integer(0);
    const auto one=integer(1);
    const auto isReal=[](const Expr& value) {
        return value->kind==Kind::rational||value->kind==Kind::approximate||value->kind==Kind::point;
    };
    // Canonical complex values have at most one real and one imaginary
    // coordinate. Preserve either coordinate as it was stored.
    const auto coordinates=[&](const Expr& value) {
        std::pair<Expr,Expr> result;
        const auto addTerm=[&](const Expr& term) {
            if(isReal(term)&&!result.first)result.first=term;
            else if(term->kind==Kind::imaginary&&!result.second)result.second=one;
            else if(term->kind==Kind::product&&term->children.size()==2&&!result.second) {
                const auto& a=term->children[0];
                const auto& b=term->children[1];
                if(a->kind==Kind::imaginary&&isReal(b))result.second=b;
                else if(b->kind==Kind::imaginary&&isReal(a))result.second=a;
                else throw Error(1,"Unexpected coordinate in a complex precision point.");
            } else throw Error(1,"A precision comparison needs closed scalar coordinates.");
        };
        if(value->kind==Kind::sum)for(const auto& term:value->children)addTerm(term);
        else addTerm(value);
        if(!result.first)result.first=zero;
        if(!result.second)result.second=zero;
        return result;
    };
    const auto binary64AsExact=[&](const Expr& value) {
        return value->kind==Kind::approximate?storedBinary64(value->approximation):value;
    };
    const auto pointAgainst=[&](const Expr& point,const Expr& other) {
        const auto a=readPoint(*point,point->bits);
        if(other->kind==Kind::point) {
            const auto b=readPoint(*other,other->bits);
            return mpfr_cmp(a.value,b.value);
        }
        if(other->kind==Kind::approximate)return mpfr_cmp_d(a.value,other->approximation);
        const MpRational b(other->value);
        return mpfr_cmp_q(a.value,b.value);
    };
    const auto compare=[&](const Expr& a,const Expr& b) {
        tick();
        if(a->kind==Kind::point) {
            const auto order=pointAgainst(a,b);
            return (order>0)-(order<0);
        }
        if(b->kind==Kind::point) {
            const auto order=pointAgainst(b,a);
            return (order<0)-(order>0);
        }
        return compareExactRationals(binary64AsExact(a),binary64AsExact(b));
    };
    const auto a=coordinates(require(left));
    const auto b=coordinates(require(right));
    if(const auto order=compare(a.first,b.first);order!=0)return order;
    return complex()?compare(a.second,b.second):0;
#else
    (void)left;
    (void)right;
    throw Error(4,"Multiple-precision comparisons require the optional MPFR backend.");
#endif
}

Expr ScalarContext::storedBinary64(double value) {
    if(!std::isfinite(value))throw Error(2,"Exact binary64 conversion requires a finite value.");
    if(value==0)return integer(0);
    constexpr int bits=std::numeric_limits<double>::digits;
    static_assert(bits==53 && std::numeric_limits<double>::radix==2);
    int exponent=0;
    const auto fraction=std::frexp(value,&exponent);
    const auto significand=static_cast<long long>(std::ldexp(fraction,bits));
    const Integer power=Integer(1)<<std::abs(exponent-bits);
    Rational exact(significand);
    if(exponent<bits)exact/=power;
    else exact*=power;
    tick();
    return state_->number(std::move(exact));
}

Expr ScalarContext::point(std::string_view significand,int exponent,unsigned bits) {
    tick();
    if(bits<2 || bits>maxPointBits || exponent < -maxPointExponent || exponent > maxPointExponent ||
       significand.empty() || significand.size()>1300)
        throw Error(1,"Invalid stored MPFR coefficient precision or exponent.");
    const bool minus=significand.front()=='-';
    const auto digits=significand.substr(minus?1:0);
    if(digits.empty() || !std::all_of(digits.begin(),digits.end(),digit))
        throw Error(1,"An MPFR significand must be a signed base-10 integer.");
    Integer integer=0;
    for(const auto c:digits) { integer*=10; integer+=c-'0'; }
    if(integer!=0 && boost::multiprecision::msb(integer)>=bits)
        throw Error(1,"Stored MPFR significand has more bits than its declared precision.");
    if(integer!=0 && std::abs(exponent+static_cast<int>(boost::multiprecision::msb(integer))+1)>maxPointExponent-4096)
        throw Error(7,"Stored MPFR significand exceeds its exponent budget.");
    if(integer!=0) {
        const unsigned shift=boost::multiprecision::lsb(integer);
        integer>>=shift;
        exponent+=static_cast<int>(shift);
    } else exponent=0;
    if(minus)integer=-integer;
    auto canonical=integer.str();
    Node node{Kind::point,"mpf("+canonical+","+std::to_string(exponent)+","+std::to_string(bits)+")",{},{}};
    node.exact=false;
    node.significand=std::move(canonical);
    node.exponent=exponent;
    node.bits=bits;
    state_->hasApproximation=true;
    return state_->intern(std::move(node));
}

Expr ScalarContext::decimalPoint(std::string_view text,unsigned digits) {
#ifdef PENTA_HAVE_MPFR
    const auto bits=workingBits(digits);
    if(text.empty()||text.size()>1200||
       !std::all_of(text.begin(),text.end(),[](char c){return digit(c)||c=='+'||c=='-'||c=='.'||c=='e'||c=='E';}))
        throw Error(1,"Invalid multiple-precision decimal text.");
    MpFloat value(bits);
    const std::string input(text);
    if(mpfr_set_str(value.value,input.c_str(),10,rounding)!=0)
        throw Error(1,"Invalid multiple-precision decimal text.");
    return storePoint(*this,value.value);
#else
    (void)text;
    (void)digits;
    throw Error(4,"Multiple-precision evaluation requires the optional MPFR backend.");
#endif
}

nlohmann::json ScalarContext::refinePointRoot(const Expr& field,std::string_view id,const Expr& initial,
                                             const Expr& tolerance,unsigned digits,unsigned iterations) {
#ifdef PENTA_HAVE_MPFR
    using Json=nlohmann::json;
    const auto coordinate=variable(id);
    if(iterations<1||iterations>128||!symbols(initial).empty()||!symbols(tolerance).empty())
        throw Error(1,"MPFR root refinement needs closed initial/tolerance values and 1 to 128 iterations.");
    const auto free=symbols(field);
    if(std::any_of(free.begin(),free.end(),[&](const auto& key){return key!=id;}))
        throw Error(1,"MPFR root refinement requires a scalar field with all parameters specialised.");
    const auto bits=workingBits(digits);
    auto initialPoint=evaluatePoint({initial,tolerance},digits,{{coordinate->name,initial}});
    auto current=readPoint(*initialPoint[0],bits);
    const auto target=readPoint(*initialPoint[1],bits);
    if(mpfr_sgn(target.value)<=0)throw Error(1,"MPFR root tolerance must be strictly positive.");
    const auto derivative=diff(field,id);
    auto assumptions=Json::array();
    for(const auto& guard:conditions())
        assumptions.push_back({{"relation",guard.relation},{"expression",source(guard.expression)}});
    MpFloat residual(bits),slope(bits),step(bits),magnitude(bits);
    std::string outcome="iteration_limit";
    unsigned steps=0;
    bool hasStep=false;
    for(;;) {
        const auto binding=storePoint(*this,current.value);
        const auto evaluated=evaluatePoint({field,derivative},digits,{{coordinate->name,binding}});
        const auto pointResidual=readPoint(*evaluated[0],bits);
        const auto pointSlope=readPoint(*evaluated[1],bits);
        mpfr_set(residual.value,pointResidual.value,rounding);
        mpfr_set(slope.value,pointSlope.value,rounding);
        if(mpfr_zero_p(residual.value)) {
            mpfr_set_zero(step.value,0);
            hasStep=true;
            outcome="converged";
            break;
        }
        if(mpfr_zero_p(slope.value)) { outcome="zero_derivative"; break; }
        mpfr_div(step.value,residual.value,slope.value,rounding);
        validatePoint(step.value);
        hasStep=true;
        mpfr_abs(magnitude.value,residual.value,rounding);
        if(mpfr_cmp(magnitude.value,target.value)<=0) {
            mpfr_abs(magnitude.value,step.value,rounding);
            if(mpfr_cmp(magnitude.value,target.value)<=0) { outcome="converged"; break; }
        }
        if(steps==iterations)break;
        MpFloat candidate(bits);
        mpfr_sub(candidate.value,current.value,step.value,rounding);
        validatePoint(candidate.value);
        if(mpfr_equal_p(current.value,candidate.value)) { outcome="stagnated"; break; }
        mpfr_set(current.value,candidate.value,rounding);
        ++steps;
    }
    const auto point=storePoint(*this,current.value);
    const auto defect=storePoint(*this,residual.value);
    const auto correction=hasStep?storePoint(*this,step.value):Expr{};
    const auto value=pointDisplay(*point).first;
    return Json{{"entries",{source(point)}},{"rows",1},{"columns",1},{"conditions",Json::array()},
        {"execution","completed"},{"representation","mpfr_point"},{"coverage","candidate_only"},
        {"evidence",outcome=="converged"?"numerical_convergence":"unchecked"},{"outcome",outcome},
        {"verification",outcome=="converged"?"numerical_convergence":"unchecked"},
        {"working_digits",digits},{"bit_precision",bits},{"rounding","nearest_even"},{"iterations",steps},
        {"provenance_conditions",std::move(assumptions)},
        {"residual",expressionGraph(*this,defect)},
        {"correction",correction?expressionGraph(*this,correction):Json()},
        {"text","MPFR Newton refinement ("+outcome+"): "+value},
        {"latex",latex(point)}};
#else
    (void)field;
    (void)id;
    (void)initial;
    (void)tolerance;
    (void)digits;
    (void)iterations;
    throw Error(4,"Multiple-precision root refinement requires the optional MPFR backend.");
#endif
}

#include "symbolic_mp_complex.inc"

std::vector<Expr> ScalarContext::evaluatePoint(const std::vector<Expr>& expressions,unsigned digits,
                                              const Substitutions& bindings,std::string_view roundingName) {
#ifdef PENTA_HAVE_MPFR
    const auto mode=pointRounding(roundingName);
    if(complex()) {
#ifdef PENTA_HAVE_MPC
        return evaluateComplexPoint(*this,expressions,workingBits(digits),bindings,mode);
#else
        throw Error(4,"Complex multiprecision evaluation requires the optional GNU MPC backend.");
#endif
    }
    const auto bits=workingBits(digits);
    std::unordered_map<const Node*,MpFloat> cache;
    std::function<mpfr_srcptr(const Expr&)> evaluate=[&](const Expr& node) -> mpfr_srcptr {
        tick(1+bits/128);
        if(const auto found=cache.find(node.get());found!=cache.end())return found->second.value;
        MpFloat out(bits);
        switch(node->kind) {
        case Kind::rational: {
            const MpRational exact(node->value);
            mpfr_set_q(out.value,exact.value,mode);
            break;
        }
        case Kind::approximate:
            mpfr_set_d(out.value,node->approximation,mode);
            break;
        case Kind::point: {
            auto stored=readPoint(*node,bits,mode);
            mpfr_swap(out.value,stored.value);
            break;
        }
        case Kind::pi:
            mpfr_const_pi(out.value,mode);
            break;
        case Kind::imaginary:
            throw Error(1,"This MPFR path currently accepts real-valued coefficients.");
        case Kind::variable: {
            const auto found=bindings.find(node->name);
            if(found==bindings.end())throw Error(1,"Missing precision binding for symbolic identifier: "+node->name);
            mpfr_set(out.value,evaluate(found->second),mode);
            break;
        }
        case Kind::sum:
            for(const auto& entry:node->children)mpfr_add(out.value,out.value,evaluate(entry),mode);
            break;
        case Kind::product:
            mpfr_set_ui(out.value,1,mode);
            for(const auto& entry:node->children)mpfr_mul(out.value,out.value,evaluate(entry),mode);
            break;
        case Kind::power:
            mpfr_pow_si(out.value,evaluate(node->children[0]),node->exponent,mode);
            break;
        case Kind::function: {
            const auto a=evaluate(node->children[0]);
            const auto b=node->children.size()==2?evaluate(node->children[1]):nullptr;
            pointFunction(node->name,out.value,a,b,mode);
            break;
        }
        }
        validatePoint(out.value);
        return cache.emplace(node.get(),std::move(out)).first->second.value;
    };
    for(const auto& guard:conditions()) {
        const int sign=mpfr_sgn(evaluate(guard.expression));
        const bool valid=guard.relation=="nonzero"?sign!=0:
            guard.relation=="nonnegative"?sign>=0:sign>0;
        if(!valid)throw Error(2,"MPFR point evaluation did not satisfy a symbolic domain condition: "+source(guard.expression));
    }
    std::vector<Expr> result;
    result.reserve(expressions.size());
    for(const auto& expression:expressions)result.push_back(storePoint(*this,evaluate(expression)));
    return result;
#else
    (void)expressions;
    (void)digits;
    (void)bindings;
    (void)roundingName;
    throw Error(4,"Multiple-precision evaluation requires the optional MPFR backend.");
#endif
}
