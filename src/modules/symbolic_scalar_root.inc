// Included by the FLINT adapter with the natural interval expression helpers.

namespace scalar_root {

enum class Sign { indeterminate, negative, zero, positive };

Sign sign(const arb_t value) {
    if(arb_is_negative(value)) return Sign::negative;
    if(arb_is_positive(value)) return Sign::positive;
    if(arb_is_zero(value)) return Sign::zero;
    return Sign::indeterminate;
}

std::string_view signText(Sign value) {
    switch(value) {
    case Sign::negative: return "negative";
    case Sign::positive: return "positive";
    case Sign::zero: return "zero";
    default: return "indeterminate";
    }
}

bool strict(Sign value) { return value==Sign::positive||value==Sign::negative; }

bool sameStrictSign(Sign left,Sign right) {
    return strict(left)&&left==right;
}

bool opposite(Sign left,Sign right) {
    return strict(left)&&strict(right)&&left!=right;
}

void readEndpoint(ScalarContext& context,const Json& raw,fmpq_t result) {
    if(raw.is_array()&&raw.size()!=1)
        throw Error(1,"A scalar root endpoint takes exactly one exact rational value.");
    const auto& endpoint=raw.is_array()?raw.at(0):raw;
    if(endpoint.is_number_integer())
        readRational(context,endpoint.dump(),result);
    else readRational(context,endpoint,result);
}

std::string rationalSource(const Rational& value) {
    return flintText(fmpq_get_str(nullptr,10,value.value));
}

Json dyadicBounds(const arb_t value,slong bits) {
    Endpoint left,right;
    arb_get_interval_arf(left.value,right.value,value,bits);
    return Json::array({dyadic(left),dyadic(right)});
}

bool guardsHold(ScalarContext& context,const std::vector<std::string>& variables,const Balls& box,
                slong bits,std::size_t first,std::size_t& remaining) {
    const auto& guards=context.conditions();
    for(std::size_t i=first;i<guards.size();++i) {
        const auto& guard=guards[i];
        IntervalExpression formula(expressionGraph(context,guard.expression),variables,bits,remaining,true);
        Ball value;
        if(!formula.evaluate(context,box,value.value,bits)) return false;
        const auto& relation=guard.relation;
        const bool known=(relation=="nonzero"&&arb_is_nonzero(value.value))||
            (relation=="nonnegative"&&arb_is_nonnegative(value.value))||
            ((relation=="positive"||relation=="branch")&&arb_is_positive(value.value));
        if(!known) return false;
    }
    return true;
}

Sign valueSign(ScalarContext& context,const IntervalExpression& evaluator,const Expr& expression,
               const std::string& variable,const Rational& point,slong bits) {
    Balls sample(1);
    Ball value;
    arb_set_fmpq(sample[0].value,point.value,bits);
    if(evaluator.evaluate(context,sample,value.value,bits)) {
        const auto certified=sign(value.value);
        if(certified!=Sign::indeterminate) return certified;
    }
    // A non-dyadic exact root can leave a nonzero ball radius even when
    // substituting the rational point makes the exact expression vanish.
    const auto coordinate=context.rational(rationalSource(point));
    const auto substituted=context.simplify(context.substitute(expression,{{variable,coordinate}}));
    if(context.exact(substituted)&&context.isZero(substituted)) return Sign::zero;
    return Sign::indeterminate;
}

void materializeBracket(ScalarContext& context,Json& result,const ExactInterval& bracket) {
    const auto lower=rationalSource(bracket.lower),upper=rationalSource(bracket.upper);
    result["root_bounds"]=Json::array({lower,upper});
    result["entries"]=Json::array({context.source(context.rational(lower)),context.source(context.rational(upper))});
    result["rows"]=2;
    result["columns"]=1;
}

Json certify(ScalarContext& context,const Json& request) {
    const auto variables=request.at("variables").get<std::vector<std::string>>();
    const auto& entries=request.at("entries");
    for(const auto* option:{"bits","bisections"}) {
        if(request.contains(option)&&!request.at(option).is_number_integer())
            throw Error(1,"Scalar root precision and bisection counts must be exact integers.");
    }
    const auto bits=request.value("bits",std::size_t{160});
    const auto maximum=request.value("bisections",std::size_t{48});
    if(context.complex()||context.approximate()||variables.size()!=1||
       !entries.is_array()||entries.size()!=1||!request.contains("lower")||!request.contains("upper")||
       bits<32||bits>2048||maximum>128)
        throw Error(1,"A scalar root certificate needs one exact real expression, 32..2048 bits and 0..128 bisections.");
    (void)context.variable(variables.front());
    Box box(1);
    readEndpoint(context,request.at("lower"),box[0].lower.value);
    readEndpoint(context,request.at("upper"),box[0].upper.value);
    const int ordering=fmpq_cmp(box[0].lower.value,box[0].upper.value);
    if(ordering>0) throw Error(1,"The exact lower root endpoint must be at most the upper endpoint.");
    const auto precision=static_cast<slong>(bits);
    const auto expression=context.parse(entries.at(0).get<std::string>());
    std::size_t remaining=2048;
    const IntervalExpression evaluator(expressionGraph(context,expression),variables,precision,remaining,true);
    if(context.approximate()) throw Error(1,"Scalar root certification requires exact inputs.");

    auto result=base("scalar_root_certificate","partial");
    result["certificate_version"]=1;
    result["working_precision_bits"]=bits;
    result["method"]="Arb enclosure, intermediate value theorem and strict derivative sign";
    result["outcome"]="inconclusive";
    result["execution"]="partial";
    result["evidence"]="unchecked";
    result["root_count"]=-1;
    result["minimum_roots"]=0;
    result["refinements"]=0;
    result["conditions"]=Json::array();
    auto originals=Json::array();
    for(const auto& guard:context.conditions())
        originals.push_back({{"relation",guard.relation},{"expression",context.source(guard.expression)}});
    result["input"]={{"entries",entries},{"variables",variables},{"lower",Json::array({rationalSource(box[0].lower)})},
        {"upper",Json::array({rationalSource(box[0].upper)})},{"conditions",originals},{"bits",bits},{"bisections",maximum}};
    const auto exclude=[&](std::string_view proof) {
        result["execution"]="completed";
        result["coverage"]="complete_for_declared_scope";
        result["verification"]="interval_certified";
        result["evidence"]="interval_certified";
        result["outcome"]="excluded";
        result["root_count"]=0;
        result["proof"]=proof;
        result["text"]="The closed interval contains no root.";
        return result;
    };
    const Enclosure full(box,precision);
    const auto initialGuardCount=context.conditions().size();
    Ball image;
    if(!guardsHold(context,variables,full.box,precision,0,remaining)||
       !evaluator.evaluate(context,full.box,image.value,precision)) {
        result["diagnostic"]="The source expression could not be certified continuous over the whole interval.";
        result["conditions"]=originals;
        return result;
    }
    result["image_bounds"]=dyadicBounds(image.value,precision);
    if(strict(sign(image.value))) return exclude("range_excludes_zero");

    const auto left=valueSign(context,evaluator,expression,variables.front(),box[0].lower,precision);
    const auto right=valueSign(context,evaluator,expression,variables.front(),box[0].upper,precision);
    result["endpoint_signs"]=Json::array({signText(left),signText(right)});
    const bool leftZero=left==Sign::zero;
    const bool rightZero=right==Sign::zero;
    const bool endpointRoot=leftZero||rightZero;
    const bool bracketed=opposite(left,right);
    const bool separateEndpoints=leftZero&&rightZero&&ordering<0;
    Sign derivativeSign=Sign::indeterminate;
    if(ordering<0&&!separateEndpoints) {
        try {
            const auto derivative=context.diff(expression,variables.front());
            result["derivative"]=context.source(derivative);
            IntervalExpression slopes(expressionGraph(context,derivative),variables,precision,remaining,true);
            Ball range;
            if(guardsHold(context,variables,full.box,precision,initialGuardCount,remaining)&&
               slopes.evaluate(context,full.box,range.value,precision)) {
                derivativeSign=sign(range.value);
                result["derivative_bounds"]=dyadicBounds(range.value,precision);
            }
        } catch(const Error& error) {
            // Derivative or derivative-domain gaps limit uniqueness, not an
            // already proved continuous source interval or endpoint sign.
            if(error.status!=1&&error.status!=2) throw;
        }
    }
    result["derivative_sign"]=signText(derivativeSign);
    if(strict(derivativeSign)&&sameStrictSign(left,right))
        return exclude("monotone_equal_endpoint_signs");
    if(!endpointRoot&&!bracketed) {
        result["diagnostic"]="Available range and endpoint signs establish neither a root nor exclusion.";
        return result;
    }

    result["verification"]="interval_certified";
    result["evidence"]="interval_certified";
    result["minimum_roots"]=separateEndpoints?2:1;
    const bool unique=(ordering==0&&endpointRoot)||strict(derivativeSign);
    if(unique) {
        result["execution"]="completed";
        result["coverage"]="complete_for_declared_scope";
        result["outcome"]="unique_root";
        result["root_count"]=1;
        result["proof"]=ordering==0?"exact_endpoint":endpointRoot?"monotone_exact_endpoint":"monotone_sign_change";
        if(endpointRoot) {
            if(leftZero) fmpq_set(box[0].upper.value,box[0].lower.value);
            else fmpq_set(box[0].lower.value,box[0].upper.value);
        } else {
            Rational middle;
            std::size_t reduced=0;
            for(;reduced<maximum;++reduced) {
                midpoint(middle,box[0]);
                const auto center=valueSign(context,evaluator,expression,variables.front(),middle,precision);
                if(center==Sign::indeterminate) break;
                if(center==Sign::zero) {
                    fmpq_set(box[0].lower.value,middle.value);
                    fmpq_set(box[0].upper.value,middle.value);
                    ++reduced;
                    break;
                }
                if(center==left) fmpq_set(box[0].lower.value,middle.value);
                else fmpq_set(box[0].upper.value,middle.value);
            }
            result["refinements"]=reduced;
        }
        result["text"]="Exactly one root is certified in the returned bracket.";
    } else {
        result["coverage"]="existence_only";
        result["outcome"]=separateEndpoints?"multiple_endpoint_roots":"at_least_one_root";
        result["proof"]=separateEndpoints?"two_distinct_exact_endpoints":endpointRoot?"exact_endpoint":"sign_change";
        result["text"]=separateEndpoints?"Both distinct endpoints are roots. Interior root count is unresolved.":
             "At least one root is certified. Uniqueness is unresolved.";
    }
    materializeBracket(context,result,box[0]);
    return result;
}

}
