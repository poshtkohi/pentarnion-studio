// Included after the exact isomorphism verifier.
namespace rational_unital_isomorphism {
using quadratic_field::Rational;

constexpr std::string_view scope="rational_unital_2d";

struct TraceBasis {
    Vector unit;
    Vector generator;
    Rational square;
};

Vector inferUnit(ScalarContext& context,const Table& table) {
    // Solve both multiplication identities with one augmented coordinate.
    Kernel constraints(context,3);
    for(std::size_t input=0;input<2;++input)
        for(const bool unitOnLeft:{true,false}) {
            std::vector<Row> rows(2);
            for(std::size_t column=0;column<2;++column) {
                const auto& product=unitOnLeft?table.product(column,input):table.product(input,column);
                for(const auto& term:product)coefficient(context,rows[term.output],column,term.value,false);
            }
            coefficient(context,rows[input],2,context.integer(1),true);
            insertRows(constraints,std::move(rows));
        }
    for(auto candidate:constraints.basis()) {
        if(context.isZero(candidate[2]))continue;
        return {context.div(candidate[0],candidate[2]),context.div(candidate[1],candidate[2])};
    }
    throw Error(1,"The rational_unital_2d scope requires a two-sided unit in each table.");
}

Expr leftTrace(ScalarContext& context,const Table& table,const Vector& value) {
    return context.add(table.multiply(value,basisVector(context,2,0))[0],
                       table.multiply(value,basisVector(context,2,1))[1]);
}

TraceBasis traceBasis(ScalarContext& context,const Table& table,const Json& data) {
    auto unit=readIsomorphismUnit(context,data,2);
    if(unit.empty())unit=inferUnit(context,table);
    checkIsomorphismUnit(context,table,unit);
    const auto index=context.isZero(unit[1])?1u:0u;
    auto generator=basisVector(context,2,index);
    const auto shift=context.div(leftTrace(context,table,generator),context.integer(2));
    for(std::size_t i=0;i<2;++i)generator[i]=context.sub(generator[i],context.mul(shift,unit[i]));
    if(!context.isZero(leftTrace(context,table,generator)))
        throw Error(4,"The trace-zero generator failed its exact trace check.");

    const auto square=table.multiply(generator,generator);
    const auto unitIndex=context.isZero(unit[0])?1u:0u;
    const auto factor=context.div(square[unitIndex],unit[unitIndex]);
    verifyEquation(context,square,{context.mul(factor,unit[0]),context.mul(factor,unit[1])});
    return {std::move(unit),std::move(generator),quadratic_field::rationalFromGraph(expressionGraph(context,factor))};
}

Json classify(ScalarContext& context,const Json& request) {
    const auto& sourceData=request.at("source");
    const auto& targetData=request.at("target");
    if(sourceData.at("dimension")!=2||targetData.at("dimension")!=2||
       context.complex()||context.approximate()||!context.conditions().empty()||
       sourceData.at("coefficient_domain")!="rational"||targetData.at("coefficient_domain")!="rational")
        throw Error(1,"The rational_unital_2d scope requires two exact rational two-dimensional algebras.");
    if(request.contains("max_nodes"))
        throw Error(1,"max_nodes applies to the signed_permutation scope.");
    const Table source(context,sourceData),target(context,targetData);
    const auto a=traceBasis(context,source,sourceData),b=traceBasis(context,target,targetData);
    Json classification{{"classification_method","trace_zero_square_class"},{"search_scope",scope},
        {"coverage","all_rational_linear_isomorphisms"},{"source_square",a.square.str()},
        {"target_square",b.square.str()},{"source_trace_generator",expressionEntries(context,a.generator)},
        {"target_trace_generator",expressionEntries(context,b.generator)}};
    std::optional<Rational> scale;
    std::string_view obstruction;
    if(a.square==0&&b.square==0)scale=Rational(1);
    else if(a.square==0||b.square==0)obstruction="zero_square_mismatch";
    else {
        const Rational ratio=a.square/b.square;
        quadratic_field::checkCoefficient(ratio);
        classification["square_ratio"]=ratio.str();
        context.tick();
        scale=quadratic_field::rationalSquareRoot(ratio);
        if(!scale)obstruction=ratio<0?"opposite_square_signs":"nonsquare_ratio";
    }
    if(!scale) {
        Json result{{"execution","completed"},{"representation","exact_isomorphism_search"},
            {"outcome","no_rational_isomorphism"},{"verification","exact_square_class_obstruction"},
            {"evidence","exact_square_class_obstruction"},{"conditions",Json::array()},
            {"source_algebra_id",sourceData.at("algebra_id")},{"target_algebra_id",targetData.at("algebra_id")},
            {"invertible",false},{"products_verified",0},{"obstruction",obstruction},
            {"diagnostic","The checked trace-zero squares have different rational square classes."}};
        result.update(classification);
        return result;
    }

    if(*scale==0||(*scale)*(*scale)*b.square!=a.square)
        throw Error(4,"The rational generator scale failed its square identity.");
    const auto inverse=context.linearSolve({{a.unit[0],a.generator[0]},{a.unit[1],a.generator[1]}},
        {basisVector(context,2,0),basisVector(context,2,1)});
    const auto s=context.rational(scale->str());
    Vector map;
    for(std::size_t i=0;i<2;++i)
        for(std::size_t j=0;j<2;++j)
            map.push_back(context.add(context.mul(b.unit[i],inverse[0][j]),
                              context.mul(context.mul(s,b.generator[i]),inverse[1][j])));
    auto candidate=request;
    candidate["point"]=expressionEntries(context,map);
    candidate["source"]["unit"]=expressionEntries(context,a.unit);
    candidate["target"]["unit"]=expressionEntries(context,b.unit);
    auto result=verifyIsomorphism(context,candidate);
    if(result.at("outcome")!="certified_isomorphism")
        throw Error(4,"The rational trace-basis map failed independent isomorphism verification.");
    classification["generator_scale"]=scale->str();
    result.update(classification);
    return result;
}
} // namespace rational_unital_isomorphism
