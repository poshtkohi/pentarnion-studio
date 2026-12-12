// Included inside penta::symbolic::core, after the shared point codec.
#ifdef PENTA_HAVE_MPC
namespace {
constexpr auto complexRounding=MPC_RNDNN;

struct MpComplex {
    mpc_t value;
    explicit MpComplex(unsigned bits) { mpc_init2(value,bits); mpc_set_ui(value,0,complexRounding); }
    MpComplex(MpComplex&& source) noexcept : MpComplex(2) { mpc_swap(value,source.value); }
    MpComplex(const MpComplex&) = delete;
    ~MpComplex() { mpc_clear(value); }
};

void complexPointFunction(std::string_view name,mpc_ptr result,mpc_srcptr argument,
                          mpc_srcptr other,mpfr_rnd_t coordinateMode) {
    const auto mode=MPC_RND(coordinateMode,coordinateMode);
    if(name=="mpadd"){mpc_add(result,argument,other,mode);return;}
    if(name=="mpsub"){mpc_sub(result,argument,other,mode);return;}
    if(name=="mpmul"){mpc_mul(result,argument,other,mode);return;}
    if(name=="mpdiv"){mpc_div(result,argument,other,mode);return;}
    if(name=="mppow"){mpc_pow(result,argument,other,mode);return;}
    if(other)throw Error(1,"This binary function has no complex multiprecision implementation in Studio: "+std::string(name));
    using Unary=int(*)(mpc_ptr,mpc_srcptr,mpc_rnd_t);
    static constexpr std::pair<std::string_view,Unary> functions[] = {
        {"sqrt",mpc_sqrt},{"exp",mpc_exp},{"log",mpc_log},{"log10",mpc_log10},
        {"sin",mpc_sin},{"cos",mpc_cos},{"tan",mpc_tan},
        {"asin",mpc_asin},{"acos",mpc_acos},{"atan",mpc_atan},
        {"sinh",mpc_sinh},{"cosh",mpc_cosh},{"tanh",mpc_tanh},
        {"asinh",mpc_asinh},{"acosh",mpc_acosh},{"atanh",mpc_atanh},{"conj",mpc_conj}
    };
    if(const auto function=std::find_if(std::begin(functions),std::end(functions),
        [name](const auto& item){return item.first==name;});function!=std::end(functions)) {
        function->second(result,argument,mode);
        return;
    }
    static constexpr std::pair<std::string_view,Unary> reciprocalFunctions[] = {
        {"sec",mpc_cos},{"csc",mpc_sin},{"sech",mpc_cosh},{"csch",mpc_sinh}
    };
    if(const auto function=std::find_if(std::begin(reciprocalFunctions),std::end(reciprocalFunctions),
        [name](const auto& item){return item.first==name;});function!=std::end(reciprocalFunctions)) {
        function->second(result,argument,mode);
        mpc_ui_div(result,1,result,mode);
        return;
    }
    if(name=="cot"||name=="coth") {
        MpComplex denominator(static_cast<unsigned>(mpc_get_prec(result)));
        (name=="cot"?mpc_cos:mpc_cosh)(result,argument,mode);
        (name=="cot"?mpc_sin:mpc_sinh)(denominator.value,argument,mode);
        mpc_div(result,result,denominator.value,mode);
        return;
    }
    const auto real=mpc_realref(result);
    if(name=="abs")mpc_abs(real,argument,coordinateMode);
    else if(name=="arg")mpc_arg(real,argument,coordinateMode);
    else if(name=="realpart")mpfr_set(real,mpc_realref(argument),coordinateMode);
    else if(name=="imagpart")mpfr_set(real,mpc_imagref(argument),coordinateMode);
    else throw Error(1,"This function has no complex multiprecision implementation in Studio: "+std::string(name));
}

Expr combineComplexPoint(ScalarContext& context,Expr real,const Expr& imaginary,const Expr& unit) {
    if(imaginary->significand=="0")return real;
    auto imaginaryTerm=context.mul(unit,imaginary);
    return real->significand=="0"?std::move(imaginaryTerm):context.add(real,imaginaryTerm);
}

std::vector<Expr> evaluateComplexPoint(ScalarContext& context,const std::vector<Expr>& expressions,
                                       unsigned bits,const Substitutions& bindings,
                                       mpfr_rnd_t coordinateMode,
                                       std::vector<std::pair<Expr,Expr>>* coordinateOutput=nullptr) {
    const auto mode=MPC_RND(coordinateMode,coordinateMode);
    std::unordered_map<const Node*,MpComplex> values;
    std::function<mpc_srcptr(const Expr&)> evaluate=[&](const Expr& node) -> mpc_srcptr {
        context.tick(2+bits/64);
        if(const auto cached=values.find(node.get());cached!=values.end())return cached->second.value;
        MpComplex out(bits);
        switch(node->kind) {
        case Kind::rational: {
            const MpRational exact(node->value);
            mpfr_set_q(mpc_realref(out.value),exact.value,coordinateMode);
            break;
        }
        case Kind::approximate:
            mpfr_set_d(mpc_realref(out.value),node->approximation,coordinateMode);
            break;
        case Kind::point: {
            const auto coefficient=readPoint(*node,bits,coordinateMode);
            mpfr_set(mpc_realref(out.value),coefficient.value,coordinateMode);
            break;
        }
        case Kind::pi:
            mpfr_const_pi(mpc_realref(out.value),coordinateMode);
            break;
        case Kind::imaginary:
            mpfr_set_ui(mpc_imagref(out.value),1,coordinateMode);
            break;
        case Kind::variable: {
            const auto found=bindings.find(node->name);
            if(found==bindings.end())throw Error(1,"Missing complex precision binding: "+node->name);
            mpc_set(out.value,evaluate(found->second),mode);
            break;
        }
        case Kind::sum:
            for(const auto& child:node->children)mpc_add(out.value,out.value,evaluate(child),mode);
            break;
        case Kind::product:
            mpc_set_ui(out.value,1,mode);
            for(const auto& child:node->children)mpc_mul(out.value,out.value,evaluate(child),mode);
            break;
        case Kind::power:
            mpc_pow_si(out.value,evaluate(node->children.at(0)),node->exponent,mode);
            break;
        case Kind::function: {
            const auto first=evaluate(node->children.at(0));
            const auto second=node->children.size()==2?evaluate(node->children.at(1)):nullptr;
            complexPointFunction(node->name,out.value,first,second,coordinateMode);
            break;
        }
        }
        validatePoint(mpc_realref(out.value));
        validatePoint(mpc_imagref(out.value));
        return values.emplace(node.get(),std::move(out)).first->second.value;
    };
    for(const auto& guard:context.conditions()) {
        const auto value=evaluate(guard.expression);
        const bool real=mpfr_zero_p(mpc_imagref(value))!=0;
        const auto sign=mpfr_sgn(mpc_realref(value));
        const bool valid=guard.relation=="nonzero"?(!real||sign!=0):
            guard.relation=="nonnegative"?(real&&sign>=0):
            guard.relation=="branch"?(!real||sign>0):(real&&sign>0);
        if(!valid)throw Error(2,"Complex point evaluation did not satisfy the symbolic domain condition: "+
            context.source(guard.expression));
    }
    const auto imaginary=context.parse("I");
    std::vector<Expr> output;
    output.reserve(expressions.size());
    for(const auto& expression:expressions) {
        const auto point=evaluate(expression);
        auto real=storePoint(context,mpc_realref(point));
        auto coordinate=storePoint(context,mpc_imagref(point));
        if(coordinateOutput)coordinateOutput->emplace_back(std::move(real),std::move(coordinate));
        else output.push_back(combineComplexPoint(context,std::move(real),coordinate,imaginary));
    }
    return output;
}
}
#endif
