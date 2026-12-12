// Shared exact rational boxes for correlated scale and dependent-density certificates.
namespace model_box {
using feasibility::rational_box::Interval;
using feasibility::rational_box::Box;
using feasibility::rational_box::multiply;

Rational closed(Ring& ring,const Json& value) {
    const auto polynomial=ring.polynomial(value);
    if(!constantPolynomial(polynomial))throw Error(1,"Box limits must be closed exact rational scalars.");
    return constantCoefficient(polynomial);
}

Box read(Ring& ring,const Json& request,bool strict) {
    const auto& lower=request.at("lower");
    const auto& upper=request.at("upper");
    const auto n=ring.ids.size();
    if(n<1||n>4||!lower.is_array()||!upper.is_array()||lower.size()!=n||upper.size()!=n)
        throw Error(1,"Supply lower and upper exact columns for 1..4 declared box coordinates.");
    Box box;
    for(std::size_t i=0;i<n;++i) {
        const auto low=closed(ring,lower.at(i)),high=closed(ring,upper.at(i));
        if(high<low||(strict&&high==low))throw Error(1,"Box lower and upper limits must be ordered.");
        box.push_back({low,high});
    }
    return box;
}

std::vector<Box> partition(const Box& support,std::size_t mask,unsigned depth) {
    std::vector<std::size_t> axes;
    for(std::size_t i=0;i<support.size();++i)
        if((mask&(std::size_t{1}<<i))&&support[i].lower!=support[i].upper)axes.push_back(i);
    std::vector<Box> boxes{support};
    if(axes.empty())return boxes;
    for(unsigned level=0;level<depth;++level) {
        const auto axis=axes[level%axes.size()];
        const auto count=boxes.size();
        for(std::size_t i=0;i<count;++i) {
            auto other=boxes[i];
            const Rational middle=(other[axis].lower+other[axis].upper)/2;
            boxes[i][axis].upper=middle;
            other[axis].lower=middle;
            boxes.push_back(std::move(other));
        }
    }
    return boxes;
}

Interval power(Ring& ring,const Interval& range,unsigned exponent) {
    if(!exponent)return {1,1};
    if(exponent>128)throw Error(7,"Exact box evaluation supports powers at most 128.");
    const auto left=scalarPower(ring,range.lower,exponent),right=scalarPower(ring,range.upper,exponent);
    return {exponent%2==0&&range.lower<=0&&range.upper>=0?Rational(0):std::min(left,right),std::max(left,right)};
}

Interval bounds(Ring& ring,const Polynomial& polynomial,const Box& box) {
    std::vector<std::map<unsigned,Interval>> cached(box.size());
    Interval output{0,0};
    for(const auto& [powers,coefficient]:polynomial) {
        Interval term{coefficient,coefficient};
        for(std::size_t i=0;i<box.size();++i)if(powers[i]) {
            auto [record,inserted]=cached[i].try_emplace(powers[i]);
            if(inserted)record->second=power(ring,box[i],powers[i]);
            term=multiply(term,record->second);
            ring.context.tick();
        }
        output.lower+=term.lower;
        output.upper+=term.upper;
        checkCoefficient(output.lower);
        checkCoefficient(output.upper);
    }
    return output;
}

std::optional<Interval> fractionBounds(Ring& ring,const Ring::Fraction& fraction,const Box& box) {
    const auto denominator=bounds(ring,fraction.denominator,box);
    if(denominator.lower<=0&&denominator.upper>=0)return {};
    const Interval inverse{Rational(1)/denominator.upper,Rational(1)/denominator.lower};
    return multiply(bounds(ring,fraction.numerator,box),inverse);
}

bool holds(const Interval& range,std::string_view relation) {
    if(relation=="positive"||relation=="branch")return range.lower>0;
    if(relation=="nonnegative")return range.lower>=0;
    if(relation=="nonzero")return range.lower>0||range.upper<0;
    return false;
}

void merge(std::optional<Interval>& range,const Interval& value) {
    if(!range) {range=value;return;}
    range->lower=std::min(range->lower,value.lower);
    range->upper=std::max(range->upper,value.upper);
}

Json matrix(const std::vector<Interval>& intervals) {
    auto entries=Json::array();
    for(const auto& interval:intervals) {
        entries.push_back(interval.lower.str());
        entries.push_back(interval.upper.str());
    }
    return {{"rows",intervals.size()},{"columns",2},{"entries",std::move(entries)}};
}

unsigned subdivisionDepth(const Json& request,unsigned fallback) {
    const auto depth=request.value("box_depth",fallback);
    if(depth>8)throw Error(1,"Use dyadic box_depth in 0..8.");
    return depth;
}
} // namespace model_box

namespace rational_scale_boxes {
using model_box::Interval;
using rational_operator::RF;

RF power(ParameterField& field,RF base,int exponent) {
    unsigned count=static_cast<unsigned>(exponent<0?-exponent:exponent);
    if(exponent<0)base=rational_operator::inverse(field,base);
    RF value{1,{}};
    while(count) {
        if(count%2)value=field.multiply(value,base);
        count/=2;
        if(count)base=field.multiply(base,base);
    }
    return value;
}

struct Scale {
    unsigned degree;
    Ring::Fraction combined;
    std::vector<int> integralExponents;
};

Json solve(Ring& ring,const Json& request) {
    requireRationalFunctionParameters(ring);
    const auto support=model_box::read(ring,request,false);
    const auto& anchors=request.at("anchors");
    const auto& maps=request.at("anchor_maps");
    const auto rows=request.value("matrix_rows",0u),columns=request.value("matrix_columns",0u);
    const auto bits=request.value("root_bits",48u);
    if(ring.context.approximate()||ring.context.complex()||rows<1||rows>16||columns<1||columns>16||
       !anchors.is_array()||anchors.empty()||anchors.size()>4||!maps.is_array()||maps.size()!=anchors.size()||
       bits<8||bits>96)
        throw Error(1,"Use an exact dimension matrix, 1..4 rational anchor maps, and root_bits in 8..96.");
    ScalarContext dimensions(false,[&](std::size_t count){ring.context.tick(count);});
    auto ones=Json::array();
    for(std::size_t i=0;i<anchors.size();++i)ones.push_back("1");
    const auto source=quadratic_field::exactDimensionScales(dimensions,{{"matrix_rows",rows},{"matrix_columns",columns},
        {"entries",request.at("entries")},{"anchors",anchors},{"anchor_scales",std::move(ones)}});
    const auto& anchorExponents=source.at("anchor_exponents");
    ParameterField field{ring};
    std::vector<RF> factors;
    for(const auto& map:maps) {
        const auto ratio=readRationalFunction(ring,map);
        factors.push_back(field.fromFraction(ratio));
    }
    std::vector<std::pair<std::string,Ring::Fraction>> guards;
    for(const auto& guard:ring.context.conditions())
        guards.emplace_back(guard.relation,ring.fraction(expressionGraph(ring.context,guard.expression)));

    auto report=status("unchecked","shared_positive_rational_anchor_maps_over_complete_dyadic_box_cover");
    report["outcome"]="scale_domain_unresolved";
    report["anchor_exponents"]=anchorExponents;
    report["conditions"]=Json::array();
    report["root_bits"]=bits;
    const auto boxes=model_box::partition(support,(std::size_t{1}<<support.size())-1,model_box::subdivisionDepth(request,5));
    report["boxes_checked"]=0;
    std::vector<std::vector<Interval>> localAnchors;
    std::vector<std::optional<Interval>> anchorIntervals(factors.size());
    for(const auto& box:boxes) {
        for(const auto& [relation,guard]:guards) {
            const auto value=model_box::fractionBounds(ring,guard,box);
            if(!value||!model_box::holds(*value,relation))return report;
        }
        auto& bounds=localAnchors.emplace_back();
        for(std::size_t i=0;i<factors.size();++i) {
            const auto interval=model_box::fractionBounds(ring,field.toFraction(factors[i]),box);
            if(!interval||interval->lower<=0)return report;
            bounds.push_back(*interval);
            model_box::merge(anchorIntervals[i],*interval);
        }
        report["boxes_checked"]=localAnchors.size();
    }
    if(ring.context.approximate())throw Error(1,"Anchor rational maps must be exact.");
    std::vector<Scale> scales;
    quadratic_field::Field exact(ring.context);
    for(std::size_t j=0;j<columns;++j) {
        std::vector<Rational> exponents;
        Integer lcm=1;
        for(std::size_t i=0;i<factors.size();++i) {
            const Rational exponent(anchorExponents.at("entries").at(i*columns+j).get<std::string>());
            const auto divisor=denominator(exponent);
            lcm=(lcm/quadratic_field::dimensionExponentGcd(exact,lcm,divisor))*divisor;
            if(lcm>64)throw Error(7,"The shared anchor scale root order exceeds 64.");
            exponents.push_back(exponent);
        }
        RF radicand{1,{}};
        std::vector<int> powers;
        for(std::size_t i=0;i<factors.size();++i) {
            const Integer exponent=numerator(exponents[i])*(lcm/denominator(exponents[i]));
            if(exponent< -128||exponent>128)throw Error(7,"The shared integral anchor exponent exceeds 128.");
            powers.push_back(exponent.convert_to<int>());
            radicand=field.multiply(radicand,power(field,factors[i],powers.back()));
        }
        scales.push_back({lcm.convert_to<unsigned>(),field.toFraction(radicand),std::move(powers)});
    }
    std::vector<Interval> results,reciprocals;
    auto certificates=Json::array();
    for(const auto& scale:scales) {
        std::optional<Interval> overall;
        for(std::size_t k=0;k<boxes.size();++k) {
            Interval direct{1,1};
            for(std::size_t j=0;j<factors.size();++j) {
                const auto exponent=scale.integralExponents[j];
                const auto& base=localAnchors[k][j];
                auto span=model_box::power(ring,base,static_cast<unsigned>(exponent<0?-exponent:exponent));
                if(exponent<0)span={Rational(1)/span.upper,Rational(1)/span.lower};
                direct=model_box::multiply(direct,span);
            }
            const auto combined=model_box::fractionBounds(ring,scale.combined,boxes[k]);
            if(combined) {
                direct.lower=std::max(direct.lower,combined->lower);
                direct.upper=std::min(direct.upper,combined->upper);
            }
            if(direct.lower<=0||direct.upper<direct.lower)
                throw Error(4,"The shared rational scale enclosure failed its exact bound check.");
            model_box::merge(overall,direct);
        }
        const auto low=quadratic_field::enclosePositiveScaleRoot(exact,overall->lower,scale.degree,bits);
        const auto high=quadratic_field::enclosePositiveScaleRoot(exact,overall->upper,scale.degree,bits);
        results.push_back({low.lower,high.upper});
        reciprocals.push_back({Rational(1)/high.upper,Rational(1)/low.lower});
        certificates.push_back({{"root_degree",scale.degree},{"radicand_numerator",ring.source(scale.combined.numerator)},
            {"radicand_denominator",ring.source(scale.combined.denominator)},
            {"radicand_lower",overall->lower.str()},{"radicand_upper",overall->upper.str()}});
    }
    std::vector<Interval> positiveAnchors;
    for(const auto& interval:anchorIntervals)positiveAnchors.push_back(*interval);
    report.update(model_box::matrix(results));
    report["anchor_intervals"]=model_box::matrix(positiveAnchors);
    report["reciprocal_scales"]=model_box::matrix(reciprocals);
    report["scale_certificate"]=std::move(certificates);
    report["outcome"]="certified_scale_bounds";
    report["verification"]="algebraic_certificate_verified";
    report["evidence"]="exact_dimension_identity_shared_rational_boxes_and_directed_root_bounds";
    return report;
}
} // namespace rational_scale_boxes
