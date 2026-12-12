std::vector<Expr> ScalarContext::precisionTensorOrderStatistic(const std::vector<Expr>& input,
    std::size_t rows,std::size_t inner,unsigned digits,std::string_view roundingName,
    std::string_view operation,const Expr& probability) {
    if(complex()||!conditions().empty()||!rows||!inner||inner>4096||rows>4096/inner||
       input.size()!=rows*inner)
        throw Error(1,"Tensor order statistics require 1 to 4096 closed ordered real cells.");
    if(operation!="min"&&operation!="max"&&operation!="range"&&operation!="quantile")
        throw Error(1,"Unknown precision tensor order statistic.");
    if(probability->kind!=Kind::rational||probability->value<0||probability->value>1)
        throw Error(1,"The tensor quantile probability must be an exact rational in [0,1].");
    if(!digits&&(approximate()||!std::ranges::all_of(input,[](const auto& value){return value->kind==Kind::rational;})))
        throw Error(1,"Exact tensor order statistics require rational entries.");

    const auto values=digits?evaluatePoint(input,digits,{},roundingName):input;
    const auto compare=[&](const Expr& a,const Expr& b) {
        tick();
        return digits?comparePrecisionScalars(a,b)<0:a->value<b->value;
    };
    const Rational position=probability->value*(inner-1);
    const Integer base=numerator(position)/denominator(position);
    const auto index=base.convert_to<std::size_t>();
    const Rational fraction=position-base;
    std::vector<Expr> result,group;
    result.reserve(rows);
    group.reserve(inner);
    for(std::size_t row=0;row<rows;++row) {
        group.clear();
        for(std::size_t k=0;k<inner;++k) {
            tick();
            group.push_back(values[row+rows*k]);
        }
        std::sort(group.begin(),group.end(),compare);
        if(operation=="min"||operation=="max") {
            result.push_back(operation=="min"?group.front():group.back());
            continue;
        }
        if(operation=="quantile"&&fraction==0) {
            result.push_back(group[index]);
            continue;
        }
        const bool span=operation=="range";
        const auto& low=span?group.front():group[index];
        const auto& high=span?group.back():group[index+1];
        if(!digits) {
            const Rational difference=high->value-low->value;
            const Rational value=span?difference:Rational(low->value+difference*fraction);
            bound(value);
            result.push_back(state_->number(value));
            continue;
        }
#ifdef PENTA_HAVE_MPFR
        const auto bits=workingBits(digits);
        const auto mode=pointRounding(roundingName);
        const auto a=readPoint(*low,bits,mode),b=readPoint(*high,bits,mode);
        MpFloat out(bits);
        if(span) {
            mpfr_sub(out.value,b.value,a.value,mode);
        } else {
            // Interpolate the two stored dyadic point values exactly,
            // then apply the requested rounding once.
            const auto exponentComplexity=std::abs(low->exponent)+std::abs(high->exponent);
            tick(4+bits/32+static_cast<std::size_t>(exponentComplexity)/128);
            MpRational left(0),difference(0),weight(fraction);
            mpfr_get_q(left.value,a.value);
            mpfr_get_q(difference.value,b.value);
            mpq_sub(difference.value,difference.value,left.value);
            mpq_mul(difference.value,difference.value,weight.value);
            mpq_add(difference.value,difference.value,left.value);
            mpfr_set_q(out.value,difference.value,mode);
        }
        result.push_back(storePoint(*this,out.value));
#else
        throw Error(4,"Point tensor order statistics require the optional MPFR backend.");
#endif
    }
    return result;
}
