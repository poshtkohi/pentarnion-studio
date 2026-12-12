using FieldPolynomial = std::vector<Number>;

void trimFieldPolynomial(FieldPolynomial& polynomial) {
    while(!polynomial.empty()&&polynomial.back().coefficients.empty())polynomial.pop_back();
}

FieldPolynomial shiftedModulus(Field& field,const Polynomial& modulus,const Number& shift,
                               const Number& scale) {
    FieldPolynomial result;
    for(auto step=modulus.rbegin();step!=modulus.rend();++step) {
        FieldPolynomial next(result.size()+1);
        next.front()=Number{Polynomial{*step}};
        for(std::size_t i=0;i<result.size();++i) {
            next[i]=field.add(next[i],field.multiply(shift,result[i]));
            next[i+1]=field.multiply(scale,result[i]);
        }
        trimFieldPolynomial(next);
        result=std::move(next);
    }
    return result;
}

std::optional<Number> commonLinearRoot(Field& field,const Polynomial& left,FieldPolynomial right) {
    FieldPolynomial previous;
    previous.reserve(left.size());
    for(const auto& coefficient:left)previous.emplace_back(Polynomial{coefficient});
    while(!right.empty()) {
        const auto inverse=field.reciprocal(right.back());
        while(previous.size()>=right.size()) {
            const auto shift=previous.size()-right.size();
            const auto scale=field.multiply(previous.back(),inverse);
            for(std::size_t index=0;index<right.size();++index)
                previous[index+shift]=field.add(previous[index+shift],
                    field.negate(field.multiply(scale,right[index])));
            trimFieldPolynomial(previous);
        }
        previous.swap(right);
    }
    if(previous.size()!=2)return {};
    return field.multiply(field.negate(previous[0]),field.reciprocal(previous[1]));
}

struct RootInterval {
    arb_t ball;
    arf_t lower,upper;

    RootInterval() { arb_init(ball); arf_init(lower); arf_init(upper); }
    ~RootInterval() { arf_clear(upper); arf_clear(lower); arb_clear(ball); }
    RootInterval(const RootInterval&) = delete;
    RootInterval& operator=(const RootInterval&) = delete;

    std::array<Rational,2> read(qqbar_srcptr root,slong bits,bool imaginary) {
        if(imaginary)qqbar_get_arb_im(ball,root,bits);
        else qqbar_get_arb_re(ball,root,bits);
        arb_get_interval_arf(lower,upper,ball,bits);
        const Rational pad=Integer(1)/Rational(Integer(1)<<bits);
        FlintRational endpoint;
        arf_get_fmpq(endpoint.value,lower);
        Rational lo=readRational(endpoint.value)-pad;
        arf_get_fmpq(endpoint.value,upper);
        return {std::move(lo),readRational(endpoint.value)+pad};
    }
};

Json transportRootSelector(ScalarContext& context,qqbar_srcptr selected) {
    const auto degree=qqbar_degree(selected);
    const bool real=qqbar_is_real(selected);
    AlgebraicRoots roots(degree),limits(5);
    qqbar_i(limits.values+4);
    context.tick(static_cast<std::size_t>(degree*degree)*64);
    qqbar_roots_fmpz_poly(roots.values,QQBAR_POLY(selected),QQBAR_ROOTS_IRREDUCIBLE);
    RootInterval bounds;
    for(const slong bits:{24L,48L,96L,144L,192L}) {
        const auto x=bounds.read(selected,bits,false);
        const auto y=real?std::array<Rational,2>{}:bounds.read(selected,bits,true);
        const std::array<Rational,4> endpoints{x[0],x[1],y[0],y[1]};
        FlintRational exact;
        bool withinBounds=true;
        for(std::size_t i=0;i<(real?2u:4u);++i) {
            if(fmpq_set_str(exact.value,endpoints[i].str().c_str(),10)!=0)
                throw Error(4,"Could not transfer an exact compositum root selector.");
            if(fmpz_bits(fmpq_numref(exact.value))>maximumModulusBits||
               fmpz_bits(fmpq_denref(exact.value))>maximumModulusBits) {
                withinBounds=false;
                break;
            }
            qqbar_set_fmpq(limits.values+i,exact.value);
            if(i>=2)qqbar_mul(limits.values+i,limits.values+i,limits.values+4);
        }
        if(!withinBounds)continue;
        bool found=false,isolated=true;
        for(slong i=0;i<degree;++i) {
            const auto root=roots.values+i;
            context.tick(32);
            if(real&&!qqbar_is_real(root))continue;
            if(qqbar_cmp_re(root,limits.values)<0||qqbar_cmp_re(root,limits.values+1)>0||
               (!real&&(qqbar_cmp_im(root,limits.values+2)<0||qqbar_cmp_im(root,limits.values+3)>0)))
                continue;
            if(!qqbar_equal(root,selected)) {
                isolated=false;
                break;
            }
            found=true;
        }
        if(found&&isolated) {
            if(real)return {{"lower",x[0].str()},{"upper",x[1].str()}};
            auto box=Json::array();
            for(const auto& endpoint:endpoints)box.push_back(endpoint.str());
            return {{"complex_box",std::move(box)}};
        }
    }
    throw Error(7,"The exact compositum root could not be isolated within the selector bounds.");
}

bool verifiesRoot(const Number& image,qqbar_srcptr selected,qqbar_srcptr primitive) {
    FlintRationalPolynomial polynomial;
    writePolynomial(polynomial.value,image.coefficients);
    return qqbar_equal_fmpq_poly_val(selected,polynomial.value,primitive)!=0;
}

Json algebraicCompositum(ScalarContext& context,Field& left,const Json& request,
                         std::string_view leftGenerator) {
    if(!request.contains("target")||!request.at("target").is_object()||
       !request.at("target").contains("generator")||!request.at("target").at("generator").is_string())
        throw Error(1,"Supply a second exact field descriptor with its generator and modulus.");
    const auto& rightOptions=request.at("target");
    const auto rightGenerator=rightOptions.at("generator").get<std::string>();
    if(rightGenerator==leftGenerator||rightOptions.contains("image"))
        throw Error(1,"A compositum needs two distinct generators and no generator image option.");
    ScalarContext rightContext(false,[&](std::size_t cost){context.tick(cost);});
    rightContext.variable(rightGenerator);
    Field right(rightContext,rightOptions,rightGenerator);
    if(!left.hasEmbedding()||!right.hasEmbedding())
        throw Error(1,"Select an exact real interval or complex rectangle for each compositum generator.");
    const auto degreeProduct=left.degree()*right.degree();
    if(degreeProduct>maximumCompositumDegreeProduct)
        throw Error(7,"The product of the input field degrees exceeds the compositum limit of 64.");

    context.variable(rightGenerator);
    AlgebraicRoots exact(4);
    const auto alpha=exact.values,beta=exact.values+1,scaled=exact.values+2,theta=exact.values+3;
    left.selectedRoot(alpha);
    right.selectedRoot(beta);
    for(slong weight=1;weight<=16;++weight) {
        context.tick(degreeProduct*degreeProduct*64);
        qqbar_mul_si(scaled,beta,weight);
        qqbar_add(theta,alpha,scaled);
        const auto dimension=static_cast<std::size_t>(qqbar_degree(theta));
        if(dimension>maximumDegree)
            throw Error(7,"The exact compositum exceeds the supported field degree of 32.");
        if(dimension<2||dimension%left.degree()!=0||dimension%right.degree()!=0)continue;
        FlintRationalPolynomial converted;
        fmpq_poly_set_fmpz_poly(converted.value,QQBAR_POLY(theta));
        Json modulus=Json::array();
        for(const auto& value:readPolynomial(converted.value))modulus.push_back(value.str());
        ScalarContext fieldContext(false,[&](std::size_t cost){context.tick(cost);});
        Field field(fieldContext,{{"modulus",modulus}},"theta");
        const auto primitive=Number{Polynomial{0,1}};
        const auto reciprocal=Number{Polynomial{Rational(1)/weight}};
        const auto source=commonLinearRoot(field,left.modulus(),
            shiftedModulus(field,right.modulus(),field.multiply(primitive,reciprocal),field.negate(reciprocal)));
        if(!source)continue;
        const auto target=field.multiply(field.add(primitive,field.negate(*source)),reciprocal);
        if(field.evaluateAt(left.modulus(),*source)!=Number{}||
           field.evaluateAt(right.modulus(),target)!=Number{}||
           field.add(*source,field.multiply(Number{Polynomial{Rational(weight)}},target))!=primitive||
           !verifiesRoot(*source,alpha,theta)||!verifiesRoot(target,beta,theta))
            throw Error(4,"The exact compositum failed an embedding or primitive-element check.");

        const std::array<FieldBinding,2> bindings{{{leftGenerator,*source},{rightGenerator,target}}};
        const auto values=readEntries(context,field,request.at("entries"),bindings);
        const auto provedConditions=field.verifiedConditions(context,bindings,theta);
        auto entries=Json::array(),sourceImage=Json::array(),targetImage=Json::array();
        std::size_t bytes=0;
        for(const auto& value:values)
            appendCoefficientRow(context,entries,value.coefficients,dimension,bytes);
        appendCoefficientRow(context,sourceImage,source->coefficients,dimension,bytes);
        appendCoefficientRow(context,targetImage,target.coefficients,dimension,bytes);
        const auto rootSelector=transportRootSelector(context,theta);
        const auto exactModulus=field.metadata().at("modulus");
        return {{"coefficient_domain","Q[theta]/(f)"},{"generator","theta"},{"field_degree",dimension},
                {"source_field",left.metadata()},{"target_field",right.metadata()},
                {"primitive_multiplier",weight},{"modulus",{{"entries",exactModulus},{"rows",dimension+1},{"columns",1}}},
                {"root_selector",rootSelector},{"verified_input_conditions",provedConditions},
                {"source_image",{{"entries",std::move(sourceImage)},{"rows",1},{"columns",dimension}}},
                {"target_image",{{"entries",std::move(targetImage)},{"rows",1},{"columns",dimension}}},
                {"representation","exact_number_field_compositum"},{"entries",std::move(entries)},
                {"rows",values.size()},{"columns",dimension},{"method","linear_gcd_and_exact_root_equality"}};
    }
    return {{"execution","partial"},{"evidence","unchecked"},{"verification","unchecked"},
            {"coverage","unresolved_cases_remain"},
            {"diagnostic","No verified primitive element was found among the 16 bounded choices."}};
}
