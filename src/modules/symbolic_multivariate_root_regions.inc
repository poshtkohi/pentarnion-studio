// Included in root_partition after the shared exact Sturm checks.

using SignMask = unsigned;
constexpr SignMask negativeSign=1, zeroSign=2, positiveSign=4;
constexpr SignMask anySign=negativeSign|zeroSign|positiveSign, nonzeroSign=negativeSign|positiveSign;

struct RegionGuard {
    std::size_t polynomial;
    SignMask allowed;
};
using RegionGuards=std::vector<RegionGuard>;

struct RootRegion {
    RegionGuards guards;
    Counts count;
};

SignMask signMask(const Rational& value) {
    return value==0?zeroSign:value<0?negativeSign:positiveSign;
}

std::string_view guardRelation(SignMask signs) {
    switch(signs) {
    case negativeSign: return "lt";
    case zeroSign: return "eq";
    case positiveSign: return "gt";
    case negativeSign|zeroSign: return "le";
    case nonzeroSign: return "ne";
    case zeroSign|positiveSign: return "ge";
    default: throw Error(4,"Invalid parameter-region sign guard.");
    }
}

SignMask obviousSigns(const Polynomial& polynomial) {
    if(polynomial.empty())return zeroSign;
    if(constantPolynomial(polynomial))return signMask(constantCoefficient(polynomial));
    SignMask nonzero=0;
    bool strictlySigned=false;
    for(const auto& [powers,coefficient]:polynomial) {
        if(std::ranges::any_of(powers,[](auto power){return power%2!=0;}))return anySign;
        nonzero|=signMask(coefficient);
        strictlySigned|=degree(powers)==0;
    }
    if(nonzero==nonzeroSign)return anySign;
    return strictlySigned?nonzero:nonzero|zeroSign;
}

class GuardPolynomials {
public:
    explicit GuardPolynomials(Ring& ring):ring_(ring) {}

    RegionGuard guard(const Polynomial& polynomial, SignMask required) {
        if(!polynomial.empty()&&polynomial.rbegin()->second<0)
            required=(required&zeroSign)|((required&negativeSign)<<2)|((required&positiveSign)>>2);
        auto monic=ring_.monic(polynomial);
        const auto old=std::ranges::find(polynomials_,monic);
        if(old!=polynomials_.end())return {static_cast<std::size_t>(old-polynomials_.begin()),required};
        signs_.push_back(obviousSigns(monic));
        polynomials_.push_back(std::move(monic));
        return {polynomials_.size()-1,required};
    }

    bool constrain(RegionGuards& assigned, RegionGuard condition) const {
        condition.allowed&=signs_[condition.polynomial];
        if(!condition.allowed)return false;
        if(condition.allowed==signs_[condition.polynomial])return true;
        const auto old=std::ranges::find_if(assigned,[&](const auto& prior){
            return prior.polynomial==condition.polynomial;
        });
        if(old==assigned.end()) {
            assigned.push_back(condition);
            return true;
        }
        old->allowed&=condition.allowed;
        return old->allowed!=0;
    }

    bool matches(const RegionGuards& guards,std::span<const Rational> point) const {
        return std::ranges::all_of(guards,[&](const auto& guard) {
            return (guard.allowed&signMask(exactAt(ring_,polynomials_[guard.polynomial],point)))!=0;
        });
    }

    const Polynomial& polynomial(std::size_t index) const {return polynomials_.at(index);}

private:
    Ring& ring_;
    std::vector<Polynomial> polynomials_;
    std::vector<SignMask> signs_;
};

struct RegionWitness {
    std::vector<Rational> sample;
    Json algebraic=Json();
};

Polynomial restrictToAxis(Ring& slice,const Polynomial& polynomial,std::size_t axis,long fixed) {
    auto result=slice.zero();
    for(const auto& [powers,coefficient]:polynomial) {
        slice.context.tick();
        const auto fixedDegree=degree(powers)-powers[axis];
        if(fixed==0&&fixedDegree!=0)continue;
        Monomial exponent{};
        exponent[0]=powers[axis];
        slice.addTerm(result,exponent,fixed<0&&fixedDegree%2!=0?-coefficient:coefficient);
    }
    return result;
}

RegionWitness findRegionWitness(Ring& ring,const GuardPolynomials& polynomials,const RegionGuards& guards) {
    constexpr std::array<long,5> trials{0,1,-1,2,-2};
    const std::size_t width=ring.ids.size(), steps=width<4?trials.size():3;
    std::size_t combinations=1;
    for(std::size_t i=0;i<width;++i)combinations*=steps;
    std::vector<Rational> point(width);
    for(std::size_t index=0;index<combinations;++index) {
        ring.context.tick();
        auto digits=index;
        for(auto& coordinate:point) {
            coordinate=trials[digits%steps];
            digits/=steps;
        }
        if(polynomials.matches(guards,point))return {std::move(point),Json()};
    }
    // A restricted slice can prove nonemptiness in the whole parameter
    // space. Its failure gives no information about the full region.
    if(guards.size()>12)return {};
    for(std::size_t axis=0;axis<width;++axis) {
        for(const long fixed:{0,1,-1}) {
            Ring slice(ring.context,{{"variables",{ring.ids[axis]}}});
            RegionWitness witness;
            try {
                feasibility::SignTable table(slice);
                std::vector<feasibility::Atom> tests;
                for(const auto& guard:guards) {
                    const auto restricted=restrictToAxis(slice,polynomials.polynomial(guard.polynomial),axis,fixed);
                    tests.push_back(table.compile({{{std::string(guardRelation(guard.allowed)),
                        expressionGraph(slice.context,slice.expression(restricted))}},false,false}));
                }
                table.visitCells([&](Json cell,const std::vector<int>& signs) {
                    if(!witness.sample.empty()||!witness.algebraic.is_null())return;
                    if(!std::ranges::all_of(tests,[&](const auto& test) {
                        return feasibility::evaluateAtom(test,signs)==feasibility::CellTruth::True;
                    }))return;
                    if(cell.at("kind")=="rational") {
                        witness.sample.assign(width,fixed);
                        witness.sample[axis]=Rational(cell.at("sample").get<std::string>());
                        if(!polynomials.matches(guards,witness.sample))
                            throw Error(4,"A parameter slice sample failed the original polynomial guards.");
                    } else {
                        cell["coordinate"]=axis+1;
                        cell["fixed_value"]=std::to_string(fixed);
                        cell["defining_polynomial"]=table.isolatingPolynomial();
                        witness.algebraic=std::move(cell);
                    }
                });
            } catch(const Error& failure) {
                if(failure.status!=7)throw;
                ring.context.tick();
            }
            if(!witness.sample.empty()||!witness.algebraic.is_null())return witness;
        }
    }
    return {};
}

void verifyAtSample(Ring& ring,const std::vector<Ring::Fraction>& source,
                    std::span<const Rational> point,const Counts& expected) {
    Ring scalar(ring.context,{{"variables",{"__penta_root_partition_check"}}});
    auto polynomial=scalar.zero();
    for(std::size_t i=0;i<source.size();++i) {
        const auto& fraction=source[i];
        const auto denominator=exactAt(ring,fraction.denominator,point);
        if(denominator==0)throw Error(4,"A certified parameter sample is a source pole.");
        Monomial exponent{};
        exponent[0]=static_cast<std::uint8_t>(source.size()-1-i);
        scalar.addTerm(polynomial,exponent,exactAt(ring,fraction.numerator,point)/denominator);
    }
    checkRootSample(scalar,polynomial,expected);
}

Json classifyMultivariate(Ring& ring,const Json& request,bool cubic) {
    const auto& source=request.at("entries");
    const std::size_t expected=cubic?4:3;
    if(ring.ids.size()>4||!source.is_array()||source.size()!=expected||ring.context.complex()||ring.context.approximate())
        throw Error(1,"Use exact real rational coefficient and ordered parameter columns with two to four parameters.");

    const auto beforePoint=ring.context.conditions().size();
    const auto point=exactCasePoint(ring,request,ring.ids.size());
    if(ring.context.conditions().size()!=beforePoint)
        throw Error(1,"Parameter specialization requires unconditional exact rationals.");
    auto& context=ring.context;
    auto sourceConditions=Json::array();
    std::vector<Expr> coefficients;
    for(const auto& input:source) {
        auto expression=context.parse(conditional::text(input));
        if(context.approximate()||!context.exact(expression))throw Error(1,"Root regions require exact rational coefficients.");
        coefficients.push_back(std::move(expression));
    }

    GuardPolynomials polynomials(ring);
    RegionGuards domain;
    for(const auto& condition:context.conditions()) {
        const auto relation=conditional::guardRelation(condition.relation);
        const auto expression=expressionGraph(context,condition.expression);
        const auto fraction=ring.fraction(expression);
        domain.push_back(polynomials.guard(fraction.denominator,nonzeroSign));
        if(relation=="ne")
            domain.push_back(polynomials.guard(fraction.numerator,nonzeroSign));
        else
            domain.push_back(polynomials.guard(ring.multiply(fraction.numerator,fraction.denominator),
                relation=="gt"?positiveSign:zeroSign|positiveSign));
        sourceConditions.push_back({{"relation",condition.relation},{"expression",context.source(condition.expression)}});
    }
    std::vector<Ring::Fraction> original;
    for(const auto& coefficient:coefficients) {
        original.push_back(ring.fraction(expressionGraph(context,coefficient)));
        domain.push_back(polynomials.guard(original.back().denominator,nonzeroSign));
    }
    if(cubic)addCubicTests(context,coefficients);
    else coefficients.push_back(context.sub(context.pow(coefficients[1],2),
        context.mul(context.mul(context.integer(4),coefficients[0]),coefficients[2])));
    const auto ratioGuard=[&](std::size_t index,SignMask signs) {
        const auto fraction=ring.fraction(expressionGraph(context,coefficients[index]));
        // On the domain, the discriminants have no additional poles.
        // Only signed comparisons require multiplying by the denominator.
        const auto value=signs==zeroSign||signs==nonzeroSign?fraction.numerator:
            ring.multiply(fraction.numerator,fraction.denominator);
        return polynomials.guard(value,signs);
    };

    std::vector<RootRegion> regions;
    RegionGuards admitted;
    bool domainExists=true;
    for(const auto& guard:domain) {
        auto outside=admitted;
        if(polynomials.constrain(outside,{guard.polynomial,anySign^guard.allowed}))
            regions.push_back({std::move(outside),{}});
        if(!polynomials.constrain(admitted,guard)) {
            domainExists=false;
            break;
        }
    }
    if(domainExists) {
        const auto append=[&](Counts count,std::initializer_list<RegionGuard> guards) {
            auto region=admitted;
            if(std::ranges::all_of(guards,[&](auto guard){return polynomials.constrain(region,guard);}))
                regions.push_back({std::move(region),count});
        };
        const auto z=[&](std::size_t i){return ratioGuard(i,zeroSign);};
        const auto nz=[&](std::size_t i){return ratioGuard(i,nonzeroSign);};
        const auto pos=[&](std::size_t i){return ratioGuard(i,positiveSign);};
        const auto neg=[&](std::size_t i){return ratioGuard(i,negativeSign);};
        if(cubic) {
            append({3,3,3,1,"cubic"},{nz(0),pos(4)});
            append({3,1,3,1,"cubic"},{nz(0),neg(4)});
            append({3,1,1,3,"cubic_triple"},{nz(0),z(4),z(5)});
            append({3,2,2,2,"cubic_double"},{nz(0),z(4),nz(5)});
            append(quadraticCounts(1,0,0,1),{z(0),nz(1),pos(6)});
            append(quadraticCounts(1,0,0,-1),{z(0),nz(1),neg(6)});
            append(quadraticCounts(1,0,0,0),{z(0),nz(1),z(6)});
            append(quadraticCounts(0,1,0,0),{z(0),z(1),nz(2)});
            append(quadraticCounts(0,0,1,0),{z(0),z(1),z(2),nz(3)});
            append(quadraticCounts(0,0,0,0),{z(0),z(1),z(2),z(3)});
        } else {
            append(quadraticCounts(1,0,0,1),{nz(0),pos(3)});
            append(quadraticCounts(1,0,0,-1),{nz(0),neg(3)});
            append(quadraticCounts(1,0,0,0),{nz(0),z(3)});
            append(quadraticCounts(0,1,0,0),{z(0),nz(1)});
            append(quadraticCounts(0,0,1,0),{z(0),z(1),nz(2)});
            append(quadraticCounts(0,0,0,0),{z(0),z(1),z(2)});
        }
    }

    auto report=status("exact_semialgebraic_root_count_partition",
        point?"complete_at_supplied_rational_parameter":"complete_multivariate_real_parameter_guards");
    report["evidence"]="exact_polynomial_sign_regions";
    report["specialized"]=point.has_value();
    report["parameter_count"]=ring.ids.size();
    report["parameters"]=ring.ids;
    report["source_conditions"]=std::move(sourceConditions);
    report["conditions"]=Json::array();
    report["entries"]=Json::array();
    report["cells"]=Json::array();
    auto samples=Json::array();
    std::size_t sampleChecks=0, unresolved=0, sampleRows=0;
    std::string summary;
    for(const auto& region:regions) {
        if(point&&!polynomials.matches(region.guards,*point))continue;
        auto witness=point?RegionWitness{*point,Json()}:findRegionWitness(ring,polynomials,region.guards);
        const auto row=report["cells"].size()+1;
        const bool rational=!witness.sample.empty(),algebraic=!witness.algebraic.is_null();
        const auto& count=region.count;
        const bool valid=count.degree!=excluded;
        auto checks=Json::array();
        for(const auto& guard:region.guards)
            checks.push_back({{"relation",guardRelation(guard.allowed)},
                              {"expression",ring.source(polynomials.polynomial(guard.polynomial))}});
        Json cell{{"kind","guard_region"},{"row",row},{"classification",count.kind},
            {"guards",std::move(checks)},{"admitted",valid},
            {"distinct_real_roots",count.real>=0?Json(count.real):Json()},
            {"distinct_complex_roots",count.complex>=0?Json(count.complex):Json()},
            {"maximum_multiplicity",count.multiplicity>=0?Json(count.multiplicity):Json()},
            {"feasibility",rational||algebraic?"proved_nonempty":"unresolved"}};
        if(rational) {
            if(valid) {
                verifyAtSample(ring,original,witness.sample,count);
                cell["sturm_count_checked"]=true;
                ++sampleChecks;
            }
            ++sampleRows;
            auto coordinates=Json::array();
            samples.push_back(std::to_string(row));
            for(const auto& coordinate:witness.sample) {
                coordinates.push_back(coordinate.str());
                samples.push_back(coordinate.str());
            }
            cell["sample"]=std::move(coordinates);
            cell["feasibility_evidence"]="exact_rational_witness";
        } else if(algebraic) {
            cell["algebraic_slice"]=std::move(witness.algebraic);
            cell["feasibility_evidence"]="exact_sturm_slice";
        } else ++unresolved;
        for(const auto column:{count.degree,count.real,count.complex,count.multiplicity,valid?1:0})
            report["entries"].push_back(std::to_string(column));
        if(!summary.empty())summary+='\n';
        summary+="Region "+std::to_string(row)+". "+describe(count);
        if(!rational&&!algebraic)summary+=" Nonemptiness unresolved.";
        report["cells"].push_back(std::move(cell));
    }
    if(report["cells"].empty()||(point&&report["cells"].size()!=1))
        throw Error(4,"Parameter root guards failed their exact specialization or coverage check.");
    report["rows"]=report["cells"].size();
    report["columns"]=5;
    report["rational_samples"]={{"rows",sampleRows},{"columns",ring.ids.size()+1},{"entries",std::move(samples)}};
    report["sample_checks"]=sampleChecks;
    report["unresolved_regions"]=unresolved;
    report["feasibility_complete"]=unresolved==0;
    report["text"]=std::move(summary);
    return report;
}
