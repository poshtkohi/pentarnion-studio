// Included after the exact matrix enclosure helpers in symbolic_flint.cpp.
Json certifyLinearFlow(ScalarContext& context,const Json& request) {
    const auto size=request.value("rows",std::size_t{});
    const auto bits=request.value("bits",std::size_t{128});
    const auto& coefficients=request.at("entries");
    const auto& initial=request.at("initial");
    const auto& time=request.at("time");
    const auto forcing=request.value("forcing",Json::array());
    if(context.complex()||context.approximate()||size<1||size>8||
       request.value("columns",std::size_t{})!=size||bits<32||bits>2048||
       !coefficients.is_array()||coefficients.size()!=size*size||!initial.is_array()||
       !time.is_array()||(time.size()!=1&&time.size()!=2)||!forcing.is_array()||
       (!forcing.empty()&&forcing.size()!=size))
        throw Error(1,"Linear flow certification needs exact rational inputs, order 1..8 and 32..2048 bits.");

    const auto precision=static_cast<slong>(bits);
    const auto n=static_cast<slong>(size);
    const auto order=forcing.empty()?n:n+1;
    const auto enclosure=[&](arb_t output,const Json& lo,const Json& hi) {
        Rational left,right;
        readRational(context,lo,left.value,4096);
        readRational(context,hi,right.value,4096);
        if(fmpq_cmp(left.value,right.value)>0)throw Error(1,"Each exact flow bound must be ordered.");
        Ball a,b;
        arb_set_fmpq(a.value,left.value,precision);
        arb_set_fmpq(b.value,right.value,precision);
        arb_union(output,a.value,b.value,precision);
    };
    const auto initialWidth=request.value("initial_columns",std::size_t{});
    if((initialWidth!=1&&initialWidth!=2)||initial.size()!=size*initialWidth)
        throw Error(1,"Supply one exact initial value or two exact bounds per coordinate.");
    Balls coordinates(static_cast<std::size_t>(order));
    for(std::size_t i=0;i<size;++i) {
        const auto offset=i*initialWidth;
        enclosure(coordinates[i].value,initial.at(offset),initial.at(offset+initialWidth-1));
    }
    if(order!=n)arb_one(coordinates.back().value);

    Ball times;
    enclosure(times.value,time.front(),time.back());
    AcbMatrix generator(order),transition(order);
    Rational coefficient;
    const auto load=[&](slong i,slong j,const Json& value) {
        readRational(context,value,coefficient.value,4096);
        const auto real=acb_realref(acb_mat_entry(generator.value,i,j));
        arb_set_fmpq(real,coefficient.value,precision);
        arb_mul(real,real,times.value,precision);
    };
    for(slong i=0;i<n;++i) {
        for(slong j=0;j<n;++j)
            load(i,j,coefficients.at(static_cast<std::size_t>(i*n+j)));
        if(order!=n)load(i,n,forcing.at(static_cast<std::size_t>(i)));
    }
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"Linear flow needs closed exact rational coefficients and domain conditions.");
    Magnitude norm;
    acb_mat_bound_inf_norm(norm.value,generator.value);
    if(mag_cmp_2exp_si(norm.value,8)>0)
        throw Error(7,"The time-scaled flow generator exceeds the supported infinity norm bound of 256.");
    const auto work=static_cast<std::size_t>(order);
    context.tick(work*work*work*(16+bits/64));
    acb_mat_exp(transition.value,generator.value,precision);

    auto result=base("rigorous_real_flow_enclosure","partial");
    result["working_precision_bits"]=bits;
    result["state_count"]=size;
    result["method"]="FLINT ACB exponential of a time-scaled exact affine generator";
    result["input"]=request;
    auto entries=Json::array();
    for(slong i=0;i<n;++i) {
        context.tick(bits/16+work);
        Ball coordinate;
        for(slong j=0;j<order;++j)
            arb_addmul(coordinate.value,acb_realref(acb_mat_entry(transition.value,i,j)),
                       coordinates[static_cast<std::size_t>(j)].value,precision);
        if(!arb_is_finite(coordinate.value)) {
            result["outcome"]="inconclusive";
            result["evidence"]="unchecked";
            result["diagnostic"]="The flow did not produce a finite enclosure at the working precision.";
            return result;
        }
        appendMatrixInterval(context,entries,coordinate.value,precision+16);
    }
    result["execution"]="completed";
    result["coverage"]="complete_for_declared_scope";
    result["verification"]="interval_certified";
    result["evidence"]="interval_certified";
    result["outcome"]="enclosed";
    result["rows"]=size;
    result["columns"]=2;
    result["entries"]=std::move(entries);
    result["conditions"]=Json::array();
    result["text"]="Certified flow bounds. Each row gives the lower and upper value of one coordinate.";
    return result;
}
