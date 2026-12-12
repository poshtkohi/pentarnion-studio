// Included by symbolic_flint.cpp after the exact endpoint transport helper.

struct ComplexBall {
    acb_t value;
    ComplexBall() { acb_init(value); }
    ~ComplexBall() { acb_clear(value); }
    ComplexBall(const ComplexBall&) = delete;
    ComplexBall& operator=(const ComplexBall&) = delete;
};

void readComplexBox(ScalarContext& context,const Json& entries,acb_t box,slong bits) {
    if(!entries.is_array()||entries.size()!=4)
        throw Error(1,"A complex enclosure input must have rows [real lower, real upper] and [imaginary lower, imaginary upper].");
    Rational lower,upper;
    Ball left,right;
    for(std::size_t axis=0;axis<2;++axis) {
        readRational(context,entries.at(2*axis),lower.value,8192);
        readRational(context,entries.at(2*axis+1),upper.value,8192);
        if(fmpq_cmp(lower.value,upper.value)>0)
            throw Error(1,"Each complex box lower endpoint must be at most its upper endpoint.");
        arb_set_fmpq(left.value,lower.value,bits);
        arb_set_fmpq(right.value,upper.value,bits);
        arb_ptr coordinate=axis==0?acb_realref(box):acb_imagref(box);
        arb_union(coordinate,left.value,right.value,bits);
    }
}

bool principalBranchCovered(const acb_t box,bool allowOrigin) {
    const auto real=acb_realref(box);
    const auto imaginary=acb_imagref(box);
    // On a strictly negative real interval, FLINT evaluates the upper-side
    // principal value. A nonreal rectangle must be wholly off the cut.
    return arb_is_positive(real)||arb_is_nonzero(imaginary)||
           (arb_is_zero(imaginary)&&(arb_is_negative(real)||
                                    (allowOrigin&&arb_is_nonnegative(real))));
}

enum class ComplexCut { None, NegativeReal, RealOutsideUnit, ImaginaryOutsideUnit, RealBelowOne };

bool inverseBranchCovered(const acb_t box,ComplexCut cut) {
    if(cut==ComplexCut::None) return true;
    const auto real=acb_realref(box);
    const auto imaginary=acb_imagref(box);
    Ball one,minusOne;
    arb_one(one.value);
    arb_set_si(minusOne.value,-1);
    switch(cut) {
    case ComplexCut::NegativeReal:
        return arb_is_nonzero(imaginary)||arb_is_positive(real);
    case ComplexCut::RealOutsideUnit:
        return arb_is_nonzero(imaginary)||(arb_gt(real,minusOne.value)&&arb_lt(real,one.value));
    case ComplexCut::ImaginaryOutsideUnit:
        return arb_is_nonzero(real)||(arb_gt(imaginary,minusOne.value)&&arb_lt(imaginary,one.value));
    case ComplexCut::RealBelowOne:
        return arb_is_nonzero(imaginary)||arb_gt(real,one.value);
    case ComplexCut::None:
        return true;
    }
    return false;
}

Json complexEnclosure(ScalarContext& context,const Json& request) {
    struct UnaryOperation {
        std::string_view name;
        void (*apply)(acb_ptr,acb_srcptr,slong);
        ComplexCut cut=ComplexCut::None;
        bool boundedSpecialFunction=false;
    };
    static constexpr UnaryOperation unary[]{
        {"exp",acb_exp},{"log",acb_log},{"sqrt",acb_sqrt},{"sin",acb_sin},{"cos",acb_cos},{"tan",acb_tan},
        {"sinh",acb_sinh},{"cosh",acb_cosh},{"tanh",acb_tanh},
        {"asin",acb_asin,ComplexCut::RealOutsideUnit},{"acos",acb_acos,ComplexCut::RealOutsideUnit},
        {"atan",acb_atan,ComplexCut::ImaginaryOutsideUnit},{"asinh",acb_asinh,ComplexCut::ImaginaryOutsideUnit},
        {"acosh",acb_acosh,ComplexCut::RealBelowOne},{"atanh",acb_atanh,ComplexCut::RealOutsideUnit},
        {"gamma",acb_gamma,ComplexCut::None,true},{"loggamma",acb_lgamma,ComplexCut::NegativeReal,true},
        {"erf",acb_hypgeom_erf,ComplexCut::None,true},{"erfc",acb_hypgeom_erfc,ComplexCut::None,true}
    };
    static constexpr std::pair<std::string_view,void (*)(acb_ptr,acb_srcptr,acb_srcptr,slong)> binary[]{
        {"add",acb_add},{"sub",acb_sub},{"mul",acb_mul},{"div",acb_div}
    };
    const auto function=request.value("function",std::string{});
    const auto unaryOp=std::find_if(std::begin(unary),std::end(unary),[&](const auto& item){return item.name==function;});
    const auto binaryOp=std::find_if(std::begin(binary),std::end(binary),[&](const auto& item){return item.first==function;});
    const bool conjugate=function=="conj";
    if(unaryOp==std::end(unary)&&binaryOp==std::end(binary)&&!conjugate)
        throw Error(1,"Unknown complex enclosure operation. See Help for the supported arithmetic, principal inverse and special functions.");
    const bool hasRhs=binaryOp!=std::end(binary);
    if(hasRhs!=request.contains("rhs"))
        throw Error(1,hasRhs?"This complex enclosure operation needs a second box.":"This complex enclosure operation takes one box.");
    const auto bits=request.value("bits",std::size_t{128});
    if(bits<32||bits>2048||request.value("rows",std::size_t{})!=2||
       request.value("columns",std::size_t{})!=2||context.approximate()||context.complex())
        throw Error(1,"Complex enclosure endpoints require an exact real 2 by 2 matrix and 32..2048 working bits.");

    const auto precision=static_cast<slong>(bits);
    ComplexBall input,rhs,image;
    context.tick(256+bits);
    readComplexBox(context,request.at("entries"),input.value,precision);
    if(hasRhs) readComplexBox(context,request.at("rhs"),rhs.value,precision);
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"A complex enclosure requires closed exact rational endpoints with resolved domain conditions.");

    auto result=base("rigorous_enclosure","partial");
    result["coefficient_domain"]="complex_rectangular_enclosure";
    result["function"]=function;
    result["working_precision_bits"]=bits;
    result["method"]="FLINT ACB rectangular arithmetic with outward-rounded dyadic endpoints";
    const auto cut=unaryOp!=std::end(unary)?unaryOp->cut:ComplexCut::None;
    result["branch"]=function=="log"||function=="sqrt"||cut!=ComplexCut::None?"principal":"none";
    result["input"]={{"entries",request.at("entries")},{"rows",2},{"columns",2},{"function",function},{"bits",bits}};
    if(hasRhs) result["input"]["rhs"]=request.at("rhs");
    const auto unresolved=[&](const char* diagnostic) {
        result["execution"]="partial";
        result["outcome"]="inconclusive";
        result["evidence"]="unchecked";
        result["diagnostic"]=diagnostic;
        return result;
    };
    if(function=="div"&&acb_contains_zero(rhs.value))
        return unresolved("The divisor enclosure cannot be certified to exclude zero.");
    if(function=="log"&&acb_contains_zero(input.value))
        return unresolved("The logarithm input enclosure cannot be certified to exclude zero.");
    if((function=="log"||function=="sqrt")&&!principalBranchCovered(input.value,function=="sqrt"))
        return unresolved("The input enclosure intersects the principal branch cut and needs a one-sided rectangle.");
    if(!inverseBranchCovered(input.value,cut))
        return unresolved("The input enclosure cannot be certified to avoid the principal branch cut or its endpoint.");
    if(function=="gamma"&&!arb_is_nonzero(acb_imagref(input.value))&&
       !arb_is_positive(acb_realref(input.value))&&arb_contains_int(acb_realref(input.value)))
        return unresolved("The gamma enclosure may contain a nonpositive integer pole.");
    if(unaryOp!=std::end(unary)&&unaryOp->boundedSpecialFunction) {
        Ball lower,upper;
        arb_set_si(lower.value,-64);
        arb_set_si(upper.value,64);
        for(const auto axis:{acb_realref(input.value),acb_imagref(input.value)})
            if(!arb_gt(axis,lower.value)||!arb_lt(axis,upper.value))
                return unresolved("This special-function enclosure requires each coordinate strictly between -64 and 64.");
    }
    if(conjugate) acb_conj(image.value,input.value);
    else if(hasRhs) binaryOp->second(image.value,input.value,rhs.value,precision);
    else unaryOp->apply(image.value,input.value,precision);
    context.tick(256+bits);
    if(!acb_is_finite(image.value))
        return unresolved("The requested operation did not produce a finite enclosure at this precision.");

    auto nativeBounds=Json::array();
    auto entries=Json::array();
    Endpoint lower,upper;
    for(const auto axis:{acb_realref(image.value),acb_imagref(image.value)}) {
        arb_get_interval_arf(lower.value,upper.value,axis,precision);
        nativeBounds.push_back(Json::array({dyadic(lower),dyadic(upper)}));
        entries.push_back(exactEndpoint(context,lower.value));
        entries.push_back(exactEndpoint(context,upper.value));
    }
    result["coverage"]="complete_for_declared_scope";
    result["verification"]="interval_certified";
    result["evidence"]="interval_certified";
    result["outcome"]="enclosed";
    result["bounds"]=nativeBounds;
    result["value"]={{"kind","complex_ball"},{"bounds",std::move(nativeBounds)}};
    result["entries"]=std::move(entries);
    result["rows"]=2;
    result["columns"]=2;
    result["conditions"]=Json::array();
    const auto displayedDigits=static_cast<slong>(std::min<std::size_t>(36,bits/3));
    result["text"]="Certified complex rectangle\nReal: "+
        flintText(arb_get_str(acb_realref(image.value),displayedDigits,0))+"\nImaginary: "+
        flintText(arb_get_str(acb_imagref(image.value),displayedDigits,0));
    return result;
}
