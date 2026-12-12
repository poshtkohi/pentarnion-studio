// Included in quadratic_field after the exact matrix reduction helpers.
inline Integer powerToLimit(Field& field,Integer base,unsigned exponent,const Integer& limit) {
    Integer result=1;
    while(exponent) {
        field.tick();
        if((exponent&1u)!=0) {
            if(base>limit||result>limit/base)return limit+1;
            result*=base;
        }
        exponent/=2;
        if(exponent)base=base>limit||base>limit/base?limit+1:Integer(base*base);
    }
    return result;
}

inline std::optional<Integer> exactPositiveRoot(Field& field,const Integer& value,unsigned degree) {
    if(degree==1||value==1)return value;
    if(degree==2) {
        const Integer root=sqrt(value);
        field.tick();
        if(root*root==value)return root;
        return {};
    }
    const auto bits=boost::multiprecision::msb(value)+1;
    Integer lower=1,upper=Integer(1)<<((bits+degree-1)/degree);
    while(lower<=upper) {
        const Integer middle=(lower+upper)>>1;
        const Integer candidate=powerToLimit(field,middle,degree,value);
        if(candidate==value)return middle;
        if(candidate<value)lower=middle+1;
        else upper=middle-1;
    }
    return {};
}

inline Number scaleRadicand(Field& field,const ExactMatrix& exponents,const ExactMatrix& scales,
                            std::size_t column,unsigned& degree) {
    Integer common=1;
    for(std::size_t i=0;i<exponents.rows;++i) {
        const Integer d=denominator(exponents(i,column).scalar);
        common=(common/dimensionExponentGcd(field,common,d))*d;
        if(common>64)throw Error(7,"Combined dimension scale root degree exceeds 64.");
    }
    degree=common.convert_to<unsigned>();
    Number radicand{1,0};
    for(std::size_t i=0;i<exponents.rows;++i) {
        const auto& exponent=exponents(i,column).scalar;
        const Integer integral=numerator(exponent)*(common/denominator(exponent));
        if(integral<-128||integral>128)throw Error(7,"Dimension scale powers exceed 128.");
        const auto value=power(field,constant(scales(i,0)),integral.convert_to<int>());
        radicand=field.multiply(radicand,value.front());
    }
    return radicand;
}

struct PositiveScaleInterval {
    Rational lower;
    Rational upper;
};

inline Rational positiveDyadic(const Integer& significand,int shift) {
    Rational value=shift>=0?Rational(Integer(significand<<shift)):
        Rational(significand)/(Integer(1)<<-shift);
    checkCoefficient(value);
    return value;
}

inline PositiveScaleInterval enclosePositiveScaleRoot(Field& field,const Rational& value,unsigned degree,
                                                      unsigned bits) {
    if(value<=0||degree==0)throw Error(4,"An anchor corner did not produce a positive scale radicand.");
    const Integer top=numerator(value),bottom=denominator(value);
    const auto numeratorRoot=exactPositiveRoot(field,top,degree);
    const auto denominatorRoot=exactPositiveRoot(field,bottom,degree);
    if(numeratorRoot&&denominatorRoot) {
        const Rational root=Rational(*numeratorRoot)/(*denominatorRoot);
        return {root,root};
    }

    // Normalize the root into [1, 2) before taking a dyadic floor.
    // Powers are compared as integers against a single exact threshold.
    const int rough=static_cast<int>(boost::multiprecision::msb(top))-
                    static_cast<int>(boost::multiprecision::msb(bottom));
    const bool above=rough>=0?top>=(bottom<<rough):(top<<-rough)>=bottom;
    const int radicandOrder=rough-(above?0:1);
    const auto order=static_cast<int>(degree);
    const int rootOrder=(radicandOrder<0?radicandOrder-order+1:radicandOrder)/order;
    const int scale=rootOrder*order;
    Integer comparisonTop=top,comparisonBottom=bottom;
    if(scale>=0)comparisonBottom<<=scale;
    else comparisonTop<<=-scale;
    comparisonTop<<=bits*degree;
    const Integer threshold=comparisonTop/comparisonBottom;
    Integer lower=Integer(1)<<bits,upper=lower<<1;
    while(upper-lower>1) {
        const Integer middle=(upper+lower)>>1;
        if(powerToLimit(field,middle,degree,threshold)<=threshold)lower=middle;
        else upper=middle;
    }
    if(powerToLimit(field,lower,degree,threshold)>threshold||
       powerToLimit(field,upper,degree,threshold)<=threshold)
        throw Error(4,"The directed dyadic bounds failed their exact power checks.");
    const auto shift=rootOrder-static_cast<int>(bits);
    return {positiveDyadic(lower,shift),positiveDyadic(upper,shift)};
}

inline Json uncertainDimensionScales(ScalarContext& context,Field& field,const ExactMatrix& exponents,
    const ExactMatrix& lowerAnchors,const ExactMatrix& upperAnchors,unsigned bits,Json report) {
    ExactMatrix bounds(exponents.columns,2),reciprocals(exponents.columns,2);
    auto certificates=Json::array();
    for(std::size_t j=0;j<exponents.columns;++j) {
        ExactMatrix lowerCorner(exponents.rows,1),upperCorner(exponents.rows,1);
        for(std::size_t i=0;i<exponents.rows;++i) {
            const bool decreases=exponents(i,j).scalar<0;
            lowerCorner(i,0)=decreases?upperAnchors(i,0):lowerAnchors(i,0);
            upperCorner(i,0)=decreases?lowerAnchors(i,0):upperAnchors(i,0);
        }
        unsigned lowerDegree=0,upperDegree=0;
        const auto minRadicand=scaleRadicand(field,exponents,lowerCorner,j,lowerDegree);
        const auto maxRadicand=scaleRadicand(field,exponents,upperCorner,j,upperDegree);
        if(lowerDegree!=upperDegree||minRadicand.scalar>maxRadicand.scalar)
            throw Error(4,"Scale extremum powers did not preserve the ordering of the anchor box.");
        const auto minimum=enclosePositiveScaleRoot(field,minRadicand.scalar,lowerDegree,bits);
        const auto maximum=minRadicand==maxRadicand?minimum:
            enclosePositiveScaleRoot(field,maxRadicand.scalar,upperDegree,bits);
        bounds(j,0)={minimum.lower,0};
        bounds(j,1)={maximum.upper,0};
        reciprocals(j,0)=field.reciprocal(bounds(j,1));
        reciprocals(j,1)=field.reciprocal(bounds(j,0));
        certificates.push_back({{"degree",lowerDegree},{"minimum_radicand",field.source(minRadicand)},
            {"maximum_radicand",field.source(maxRadicand)},
            {"minimum_root_interval",{minimum.lower.str(),minimum.upper.str()}},
            {"maximum_root_interval",{maximum.lower.str(),maximum.upper.str()}}});
    }
    report.update(exactMatrixRepresentation(context,field,bounds));
    report["reciprocal_scales"]=exactMatrixRepresentation(context,field,reciprocals);
    report["power_certificates"]=std::move(certificates);
    report["representation"]="certified_anchored_dimension_scale_bounds";
    report["outcome"]="certified_scale_bounds";
    report["evidence"]="exact_monotone_extrema_and_directed_root_bounds";
    report["verification"]="exact_identity_and_interval_checks";
    report["anchor_mode"]="interval_box";
    report["root_bits"]=bits;
    report["text"]="Certified outward scale intervals for the declared positive anchor box.";
    return report;
}

inline Json exactDimensionScales(ScalarContext& context,const Json& request) {
    if(context.approximate()||context.complex())
        throw Error(1,"Dimension scale selection requires exact real rational data.");
    const auto rows=request.at("matrix_rows").get<std::size_t>();
    const auto columns=request.at("matrix_columns").get<std::size_t>();
    const auto& suppliedColumns=request.at("anchors");
    const bool interval=request.contains("anchor_lower")||request.contains("anchor_upper");
    const bool dependent=request.contains("anchor_dependence");
    const auto latentCount=dependent?request.value("dependence_columns",std::size_t(0)):suppliedColumns.size();
    if(dependent&&(!interval||latentCount<1||latentCount>16))
        throw Error(1,"Shared anchor dependence requires a positive latent interval box of dimension 1..16.");
    if(interval?(request.contains("anchor_scales")||!request.contains("anchor_lower")||!request.contains("anchor_upper")):
                (!request.contains("anchor_scales")||request.contains("root_bits")))
        throw Error(1,"Supply exact anchor_scales or pair anchor_lower and anchor_upper, with root_bits only for intervals.");
    const auto& suppliedScales=request.at(interval?"anchor_lower":"anchor_scales");
    const auto& suppliedUpper=request.at(interval?"anchor_upper":"anchor_scales");
    if(request.contains("root_bits")&&!request.at("root_bits").is_number_integer())
        throw Error(1,"Scale root_bits must be an integer.");
    const auto bits=request.value("root_bits",48);
    if(interval&&(bits<8||bits>96))throw Error(1,"Scale root_bits must be in 8..96.");
    if(rows<1||rows>16||columns<1||columns>16||!suppliedColumns.is_array()||!suppliedScales.is_array()||
       !suppliedUpper.is_array()||suppliedColumns.empty()||suppliedColumns.size()>std::min(rows,columns)||
       suppliedScales.size()!=latentCount||suppliedUpper.size()!=latentCount)
        throw Error(1,"Supply a 1..16 by 1..16 dimension matrix and matching lists of independent anchors and positive scales.");

    Field rational(context);
    const auto dimensions=exactMatrixInput(readInputs(context,rational,request.at("entries"),{},256),rows,columns);
    const auto count=suppliedColumns.size();
    const auto indices=exactMatrixInput(readInputs(context,rational,suppliedColumns,{},16),count,1);
    const auto latentLower=exactMatrixInput(readInputs(context,rational,suppliedScales,{},16),latentCount,1);
    const auto latentUpper=interval?exactMatrixInput(readInputs(context,rational,suppliedUpper,{},16),latentCount,1):
        latentLower;
    for(std::size_t i=0;i<latentCount;++i)
        if(latentLower(i,0).scalar<=0||latentUpper(i,0).scalar<latentLower(i,0).scalar)
            throw Error(1,"Latent anchor intervals need positive lower bounds and ordered upper bounds.");
    auto anchoredScales=dependent?ExactMatrix(count,1):latentLower;
    auto upperScales=dependent?ExactMatrix(count,1):latentUpper;
    if(dependent)for(std::size_t i=0;i<count;++i)
        anchoredScales(i,0)=upperScales(i,0)=Number{1,0};
    const auto dependenceMap=dependent?
        exactMatrixInput(readInputs(context,rational,request.at("anchor_dependence"),{},256),count,latentCount):
        ExactMatrix(0,0);
    if(context.approximate())throw Error(1,"Dimension scale selection requires exact rational values.");
    const auto verifiedConditions=verifyConditions(context,rational);
    ExactMatrix anchorDimensions(rows,count);
    std::vector<bool> seen(columns);
    std::vector<std::size_t> anchors;
    for(std::size_t j=0;j<count;++j) {
        const auto& index=indices(j,0).scalar;
        if(denominator(index)!=1||index<1||index>columns||anchoredScales(j,0).scalar<=0)
            throw Error(1,"Anchor columns must be one-based integer indices with strictly positive rational scales.");
        if(upperScales(j,0).scalar<anchoredScales(j,0).scalar)
            throw Error(1,"Each anchor upper scale must be at least its positive lower scale.");
        const auto offset=index.convert_to<std::size_t>()-1;
        if(seen[offset])throw Error(1,"Anchor columns must be distinct.");
        seen[offset]=true;
        anchors.push_back(offset);
        for(std::size_t i=0;i<rows;++i)anchorDimensions(i,j)=dimensions(i,offset);
    }

    const auto reduction=exactReduce(rational,anchorDimensions);
    checkReduction(rational,anchorDimensions,reduction);
    if(reduction.pivots.size()!=count)
        throw Error(1,"Selected anchor dimensions must be linearly independent.");
    const auto transformed=exactProduct(rational,reduction.transform,dimensions);
    ExactMatrix exponents(count,columns);
    for(std::size_t i=0;i<count;++i)
        for(std::size_t j=0;j<columns;++j)exponents(i,j)=transformed(i,j);
    if(exactProduct(rational,anchorDimensions,exponents)!=dimensions)
        throw Error(1,"Selected anchor dimensions do not span all declared quantities.");

    auto report=Json{{"execution","completed"},{"coverage","complete_for_declared_scope"},
        {"representation","exact_anchored_dimension_scales"},{"coefficient_domain","Q"},
        {"verification","exact_identity_checked"},{"evidence","exact_identity_checked"},
        {"outcome","exact_rational_scales"},{"dimension_rank",count},{"quantities",columns},
        {"anchor_exponents",exactMatrixRepresentation(context,rational,exponents)},
        {"anchor_columns",exactMatrixRepresentation(context,rational,indices)},
        {"verified_input_conditions",verifiedConditions},{"conditions",Json::array()}};

    if(dependent) {
        const auto& map=dependenceMap;
        ExactMatrix transpose(latentCount,count);
        for(std::size_t i=0;i<count;++i)for(std::size_t j=0;j<latentCount;++j)
            transpose(j,i)=map(i,j);
        const auto effective=exactProduct(rational,transpose,exponents);
        report["latent_exponents"]=exactMatrixRepresentation(context,rational,effective);
        report["anchor_dependence"]=exactMatrixRepresentation(context,rational,map);
        report=uncertainDimensionScales(context,rational,effective,latentLower,latentUpper,
                                       static_cast<unsigned>(bits),std::move(report));
        report["anchor_mode"]="shared_monomial_box";
        report["evidence"]="exact_shared_monomial_extrema_and_directed_root_bounds";
        report["text"]="Certified scale intervals with shared positive monomial anchor uncertainty.";
        return report;
    }
    if(interval)return uncertainDimensionScales(context,rational,exponents,anchoredScales,upperScales,
                                               static_cast<unsigned>(bits),std::move(report));
    report["anchor_mode"]="point";
    ExactMatrix scales(columns,1),reciprocals(columns,1);
    auto certificates=Json::array();
    for(std::size_t j=0;j<columns;++j) {
        unsigned degree=0;
        const auto radicand=scaleRadicand(rational,exponents,anchoredScales,j,degree);
        const auto upper=exactPositiveRoot(rational,numerator(radicand.scalar),degree);
        const auto lower=exactPositiveRoot(rational,denominator(radicand.scalar),degree);
        if(!upper||!lower) {
            report["execution"]="partial";
            report["coverage"]="dimensions_verified_scales_not_rational";
            report["outcome"]="irrational_scale_required";
            report["problem_column"]=j+1;
            report["evidence"]="exact_dimension_identity_checked";
            report["verification"]="exact_dimension_identity_checked";
            report["radicand"]=rational.source(radicand);
            report["root_degree"]=degree;
            report["text"]="The anchor dimensions balance exactly. A positive scale is outside the rational domain.";
            return report;
        }
        scales(j,0)={Rational(*upper)/(*lower),0};
        reciprocals(j,0)=rational.reciprocal(scales(j,0));
        if(rational.multiply(scales(j,0),reciprocals(j,0))!=Number{1}||
           power(rational,constant(scales(j,0)),static_cast<int>(degree)).front()!=radicand)
            throw Error(4,"The rational scale or reciprocal failed exact verification.");
        certificates.push_back({{"degree",degree},{"radicand",rational.source(radicand)}});
    }
    for(std::size_t i=0;i<count;++i)
        if(scales(anchors[i],0)!=anchoredScales(i,0))
            throw Error(4,"The output scales did not reproduce the supplied anchors.");
    report.update(exactMatrixRepresentation(context,rational,scales));
    report["reciprocal_scales"]=exactMatrixRepresentation(context,rational,reciprocals);
    report["power_certificates"]=std::move(certificates);
    report["text"]="Exact positive rational scales and their reciprocals in declared quantity order.";
    return report;
}
