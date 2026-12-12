// Included after the common exact feasibility evaluator.
namespace rational_box {

constexpr std::size_t maximumDimensions=4,maximumPolynomials=64,maximumTerms=256;
constexpr unsigned maximumPower=16;
constexpr std::size_t maximumBoxes=512,maximumDepth=24;
using TruthMask=unsigned;
constexpr TruthMask falseValue=1,trueValue=2,undefinedValue=4;
constexpr std::array<TruthMask,3> truthBits{falseValue,trueValue,undefinedValue};

struct Interval {
    Rational lower,upper;
};

using Box=std::vector<Interval>;
using Powers=std::array<Interval,maximumPower+1>;

Interval multiply(const Interval& a,const Interval& b) {
    const std::array<Rational,4> products{a.lower*b.lower,a.lower*b.upper,a.upper*b.lower,a.upper*b.upper};
    const auto endpoints=std::minmax_element(products.begin(),products.end());
    return {*endpoints.first,*endpoints.second};
}

Powers intervalPowers(ScalarContext& context,const Interval& base) {
    Powers result;
    result[0]={1,1};
    Rational atLower=1,atUpper=1;
    for(unsigned exponent=1;exponent<=maximumPower;++exponent) {
        context.tick();
        atLower*=base.lower;
        atUpper*=base.upper;
        checkCoefficient(atLower);
        checkCoefficient(atUpper);
        const bool even=exponent%2==0;
        const bool containsZero=base.lower<=0&&base.upper>=0;
        result[exponent]={even&&containsZero?Rational(0):std::min(atLower,atUpper),
                          std::max(atLower,atUpper)};
    }
    return result;
}

constexpr unsigned signBit(int sign) {return 1u<<(sign+1);}

unsigned signsOf(const Interval& value) {
    return (value.lower<0?signBit(-1):0u)|
           (value.lower<=0&&value.upper>=0?signBit(0):0u)|
           (value.upper>0?signBit(1):0u);
}

class SignBounds {
public:
    explicit SignBounds(Ring& ring):ring_(ring) {}

    Atom compile(const SourceAtom& input) {
        return compileAtom(ring_,input,[&](Ring::Fraction fraction) {
            return FractionSign{insert(std::move(fraction.numerator)),insert(std::move(fraction.denominator))};
        });
    }

    std::vector<unsigned> on(const Box& box) {
        std::vector<Powers> powers;
        powers.reserve(box.size());
        for(const auto& axis:box)powers.push_back(intervalPowers(ring_.context,axis));
        std::vector<unsigned> signs;
        signs.reserve(polynomials_.size());
        for(const auto& polynomial:polynomials_) {
            Interval sum{0,0};
            for(const auto& [exponents,coefficient]:polynomial) {
                ring_.context.tick(box.size()+1);
                Interval term{coefficient,coefficient};
                for(std::size_t i=0;i<box.size();++i)
                    if(exponents[i])term=multiply(term,powers[i][exponents[i]]);
                sum.lower+=term.lower;
                sum.upper+=term.upper;
                checkCoefficient(sum.lower);
                checkCoefficient(sum.upper);
            }
            signs.push_back(signsOf(sum));
        }
        return signs;
    }

private:
    std::size_t insert(Polynomial polynomial) {
        if(polynomial.size()>maximumTerms||
           std::any_of(polynomial.begin(),polynomial.end(),[](const auto& term) {
               return degree(term.first)>maximumPower;
           }))
            throw Error(7,"Rational-box feasibility accepts at most 256 terms and degree 16 per polynomial.");
        const auto found=std::find(polynomials_.begin(),polynomials_.end(),polynomial);
        if(found!=polynomials_.end())return static_cast<std::size_t>(found-polynomials_.begin());
        if(polynomials_.size()>=maximumPolynomials)
            throw Error(7,"Rational-box feasibility accepts at most 64 different polynomials.");
        polynomials_.push_back(std::move(polynomial));
        return polynomials_.size()-1;
    }

    Ring& ring_;
    std::vector<Polynomial> polynomials_;
};

TruthMask atomTruths(const Atom& atom,const std::vector<unsigned>& signs) {
    const auto outside=atom.domainOnly?falseValue:undefinedValue;
    if(atom.undefined)return outside;
    TruthMask result=0;
    for(const auto& test:atom.tests) {
        const auto denominator=signs[test.value.denominator];
        const auto numerator=signs[test.value.numerator];
        const bool final=&test==&atom.tests.back();
        bool passes=false;
        if(denominator&signBit(0))result|=outside;
        for(const int d:{-1,1}) {
            if(!(denominator&signBit(d)))continue;
            for(const int n:{-1,0,1}) {
                if(!(numerator&signBit(n)))continue;
                if(test.relation=="defined"||relationHolds(test.relation,test.value.orientation*n*d))passes=true;
                else result|=final?falseValue:outside;
            }
        }
        if(final)return result|(passes?trueValue:0u);
        if(!passes)return result;
    }
    throw Error(4,"A rational-box feasibility atom lost its comparison.");
}

TruthMask combine(TruthMask left,TruthMask right,bool conjunction) {
    const auto absorber=conjunction?falseValue:trueValue;
    const auto identity=conjunction?trueValue:falseValue;
    TruthMask result=0;
    for(const auto a:truthBits)for(const auto b:truthBits) {
        if(!(left&a)||!(right&b))continue;
        const auto pair=a|b;
        result|=pair&absorber?absorber:pair&undefinedValue?undefinedValue:identity;
    }
    return result;
}

TruthMask possibleTruths(ScalarContext& context,const Json& node,const std::vector<Atom>& atoms,
                         const std::vector<unsigned>& signs,std::size_t& index) {
    context.tick();
    const auto& operation=conditional::text(node.at("op"));
    if(predicate::scalarTest(operation))return atomTruths(atoms.at(index++),signs);
    if(operation=="algebra_property") {
        const auto value=conditional::propertyTruth(node);
        return !value?falseValue|trueValue|undefinedValue:*value?trueValue:falseValue;
    }
    if(operation=="not") {
        const auto operand=possibleTruths(context,node.at("operand"),atoms,signs,index);
        return (operand&trueValue?falseValue:0u)|(operand&falseValue?trueValue:0u)|(operand&undefinedValue);
    }
    const bool conjunction=operation=="and";
    TruthMask result=conjunction?trueValue:falseValue;
    for(const auto& operand:node.at("operands"))
        result=combine(result,possibleTruths(context,operand,atoms,signs,index),conjunction);
    return result;
}

Rational bound(ScalarContext& budget,const Json& source) {
    ScalarContext context(false,[&](std::size_t amount){budget.tick(amount);});
    const auto values=conditional::parseBindings(context,{{"boxEndpoint",source}});
    const auto graph=expressionGraph(context,values.at("boxEndpoint"));
    if(graph.at("kind")!="rational")
        throw Error(1,"Every box endpoint must be an exact rational or a finite stored real number.");
    const Integer numerator(graph.at("numerator").get<std::string>());
    const Integer denominator(graph.at("denominator").get<std::string>());
    if((numerator!=0&&boost::multiprecision::msb(abs(numerator))>=96)||
       boost::multiprecision::msb(denominator)>=96)
        throw Error(7,"A rational-box endpoint exceeds 96 bits.");
    return Rational(numerator)/Integer(denominator);
}

Json boxData(const std::vector<std::string>& ids,const Box& intervals) {
    Json result=Json::object();
    for(std::size_t i=0;i<ids.size();++i)
        result[ids[i]]=Json::array({intervals[i].lower.str(),intervals[i].upper.str()});
    return result;
}

struct Cell {
    Box intervals;
    std::size_t depth;
};

Json assessBox(ScalarContext& context,const Json& predicateTree,const Json& bindings,
               const std::vector<SourceAtom>& sources,const std::set<std::string>& names,const Json& request) {
    const auto& supplied=request.at("box");
    if(!supplied.is_object()||names.empty()||names.size()>maximumDimensions||supplied.size()!=names.size())
        throw Error(1,"Supply finite rational bounds for each of 1 to 4 free symbols after applying bindings.");
    const auto integerSetting=[&](const char* key,std::size_t fallback,std::size_t minimum,std::size_t maximum) {
        const auto found=request.find(key);
        if(found==request.end())return fallback;
        if(!found->is_number_integer())throw Error(1,std::string(key)+" must be an integer.");
        const auto value=found->get<std::int64_t>();
        if(value<static_cast<std::int64_t>(minimum)||value>static_cast<std::int64_t>(maximum))
            throw Error(1,std::string(key)+" is outside its allowed range.");
        return static_cast<std::size_t>(value);
    };
    const auto boxLimit=integerSetting("max_boxes",128,1,maximumBoxes);
    const auto depthLimit=integerSetting("max_depth",16,0,maximumDepth);
    const std::vector<std::string> ids(names.begin(),names.end());
    Box domain;
    for(const auto& id:ids) {
        const auto found=supplied.find(id);
        if(found==supplied.end()||!found->is_array()||found->size()!=2)
            throw Error(1,"Each free symbol requires a lower and upper box endpoint.");
        Interval axis{bound(context,found->at(0)),bound(context,found->at(1))};
        if(axis.lower>axis.upper)throw Error(1,"A box lower endpoint must not exceed its upper endpoint.");
        domain.push_back(std::move(axis));
    }

    Ring ring(context,{{"variables",ids}});
    SignBounds table(ring);
    std::vector<Atom> atoms;
    atoms.reserve(sources.size());
    for(const auto& source:sources)atoms.push_back(table.compile(source));

    Json result={{"execution","completed"},{"coverage","complete_rational_box"},{"evidence","unchecked"},
                 {"diagnostic",""},{"variable",""},{"polynomial",""},{"domain",boxData(ids,domain)},
                 {"witness",Json::object()},{"cells",Json::array()},{"max_boxes",boxLimit},{"max_depth",depthLimit}};
    std::size_t visited=0,excluded=0,undefined=0,unresolved=0,satisfying=0;
    const auto recordCell=[&](const Cell& cell,std::string_view label) {
        result["cells"].push_back({{"kind","rational_box"},{"truth",label},{"depth",cell.depth},
                                  {"bounds",boxData(ids,cell.intervals)}});
    };
    std::vector<Cell> pending{{domain,0}};
    std::size_t next=0;
    bool witness=false;
    while(next<pending.size()&&visited<boxLimit&&!witness) {
        context.tick();
        const auto cell=std::move(pending[next++]);
        ++visited;
        std::size_t atomIndex=0;
        const auto possible=possibleTruths(context,predicateTree,atoms,table.on(cell.intervals),atomIndex);
        if(!(possible&trueValue)) {
            if(possible==undefinedValue) {
                ++undefined;
                recordCell(cell,"undefined");
            } else {
                ++excluded;
                recordCell(cell,possible==falseValue?"false":"excluded");
            }
            continue;
        }

        Json assignments=Json::object();
        auto candidate=bindings;
        for(std::size_t i=0;i<ids.size();++i) {
            const Rational middle=(cell.intervals[i].lower+cell.intervals[i].upper)/2;
            const auto encoded=middle.str();
            assignments[ids[i]]=encoded;
            candidate[ids[i]]=encoded;
        }
        // Check the original guarded formula rather than an interval relaxation.
        witness=conditional::evaluateTree(context,predicateTree,candidate)==true;
        if(witness) {
            result["witness"]={{"kind","rational_tuple"},{"assignment",std::move(assignments)}};
            if(possible==trueValue) {
                ++satisfying;
                recordCell(cell,"true");
            } else {
                ++unresolved;
                recordCell(cell,"unknown");
            }
            continue;
        }
        if(possible==trueValue)
            throw Error(4,"The rational-box truth certificate disagrees with its exact midpoint check.");

        std::size_t axis=ids.size();
        Rational relativeWidth=0;
        if(cell.depth<depthLimit)for(std::size_t i=0;i<ids.size();++i) {
            const auto& original=domain[i];
            const auto& current=cell.intervals[i];
            if(current.lower==current.upper)continue;
            const Rational width=(current.upper-current.lower)/(original.upper-original.lower);
            if(width>relativeWidth) {
                axis=i;
                relativeWidth=width;
            }
        }
        if(axis==ids.size()) {
            ++unresolved;
            recordCell(cell,"unknown");
            continue;
        }
        auto left=cell.intervals,right=cell.intervals;
        const Rational middle=(left[axis].lower+left[axis].upper)/2;
        left[axis].upper=middle;
        right[axis].lower=middle;
        pending.push_back({std::move(left),cell.depth+1});
        pending.push_back({std::move(right),cell.depth+1});
    }
    for(;next<pending.size();++next) {
        context.tick();
        ++unresolved;
        recordCell(pending[next],"unknown");
    }
    if(unresolved)result["coverage"]="partial_rational_box";
    if(witness) {
        result["status"]="feasible";
        result["evidence"]="exact_satisfying_witness";
    } else if(unresolved) {
        result["status"]="unknown";
        result["execution"]="partial";
        result["diagnostic"]="One or more boxes remained unresolved within the search limits.";
    } else if(undefined&&!excluded) {
        result["status"]="contradictory";
        result["evidence"]="exact_undefined_box";
        result["diagnostic"]="The predicate is undefined throughout the supplied box.";
    } else {
        result["status"]="contradictory";
        result["evidence"]="exact_rational_box_exclusion";
    }
    result["examined_boxes"]=visited;
    result["excluded_cells"]=excluded;
    result["satisfying_cells"]=satisfying;
    result["undefined_cells"]=undefined;
    result["unresolved_cells"]=unresolved;
    return result;
}

} // namespace rational_box
