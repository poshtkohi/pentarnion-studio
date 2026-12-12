// Exact determinantal charts over an ordered algebraic number field.
namespace algebraic_system_cases {

using Exponents = std::array<unsigned, 4>;
using Poly = std::map<Exponents, Number>;
using Univariate = std::vector<Number>;
using Indices = std::vector<std::size_t>;
using Matrix = std::vector<std::vector<Poly>>;
constexpr unsigned maximumParameterDegree = 48;
constexpr std::size_t maximumTerms = 2048;

struct Fraction { Poly numerator, denominator; };
struct Guard { bool nonzero; Poly polynomial; };
struct Pivot { Indices rows, columns; Poly determinant; };

Poly constant(Number value) {
    if (value == Number{}) return {};
    return {{Exponents{}, std::move(value)}};
}

bool isConstant(const Poly& polynomial) {
    return polynomial.empty() || (polynomial.size() == 1 && polynomial.begin()->first == Exponents{});
}

Number constantTerm(const Poly& polynomial) {
    const auto position=polynomial.find(Exponents{});
    return position==polynomial.end()?Number{}:position->second;
}

Indices oneBased(Indices indices) {
    for (auto& index : indices) ++index;
    return indices;
}

std::vector<Indices> subsets(std::size_t width,std::size_t count) {
    std::vector<Indices> result;
    Indices indices;
    const auto append=[&](auto&& recurse,std::size_t first) -> void {
        if (indices.size()==count) {
            result.push_back(indices);
            return;
        }
        for (std::size_t index=first;index+count-indices.size()<=width;++index) {
            indices.push_back(index);
            recurse(recurse,index+1);
            indices.pop_back();
        }
    };
    append(append,0);
    return result;
}

void trim(Univariate& coefficients) {
    while (!coefficients.empty() && coefficients.back()==Number{}) coefficients.pop_back();
}

class RankCases {
public:
    RankCases(ScalarContext& context,Field& field,std::string_view generator,const Json& request,
              std::span<const FieldBinding> coefficientBindings={},
              std::span<const FieldBinding> pointBindings={})
        : context_(context),field_(field),rows_(readDimension(request,"matrix_rows")),
          columns_(readDimension(request,"matrix_columns")),hasRhs_(request.contains("rhs")),
          displayNames_(request.value("names",Names{})),coefficientBindings_(coefficientBindings) {
        if (!request.contains("lower") || !request.contains("upper"))
            throw Error(1,"Algebraic rank cases require a selected real embedding via lower and upper.");
        const auto& parameters=request.at("parameters");
        if (!parameters.is_array() || parameters.empty() || parameters.size()>4)
            throw Error(1,"Declare one to four real parameter symbols for algebraic rank cases.");
        for (const auto& entry:parameters) {
            if (!entry.is_string())throw Error(1,"An algebraic rank parameter must be a declared symbol.");
            const auto& id=entry.get_ref<const std::string&>();
            if(id==generator||std::ranges::any_of(pointBindings,[&](const auto& b){return b.first==id;})||
               std::find(parameters_.begin(),parameters_.end(),id)!=parameters_.end())
                throw Error(1,"The field generators and rank parameters must be distinct.");
            context_.variable(id);
            parameters_.push_back(id);
        }
        if(request.contains("parameter_intervals")) {
            const auto bounds=readEntries(context_,field_,request.at("parameter_intervals"),coefficientBindings_);
            if(bounds.size()!=2*parameters_.size())
                throw Error(1,"Supply a lower and upper endpoint for each parameter.");
            for(std::size_t i=0;i<bounds.size();i+=2) {
                if(field_.realSign(field_.add(bounds[i+1],field_.negate(bounds[i])))<=0)
                    throw Error(1,"A parameter interval needs strictly increasing exact real endpoints.");
                intervals_.emplace_back(bounds[i],bounds[i+1]);
            }
        }
        const auto& coefficients=request.at("entries");
        if (!coefficients.is_array() || coefficients.size()!=rows_*columns_)
            throw Error(1,"Algebraic rank entries must match the matrix shape.");
        const auto rhs=request.value("rhs",Json::array());
        if (!rhs.is_array() || (hasRhs_&&rhs.size()!=rows_))
            throw Error(1,"The algebraic rank right-hand-side column must match the row count.");

        // Read all original entries before collecting source guards.
        // The scalar parser can simplify (x-a)/(x-a) to one while keeping its pole.
        for (std::size_t i=0;i<rows_;++i) {
            std::vector<Fraction> fractions;
            for (std::size_t j=0;j<columns_;++j) fractions.push_back(readFraction(coefficients.at(i*columns_+j)));
            if (hasRhs_)fractions.push_back(readFraction(rhs.at(i)));
            matrix_.push_back(clearRow(fractions));
        }

        if (request.contains("point")) {
            if(pointBindings.empty())
                point_=readEntries(context_,field_,request.at("point"));
            else readExtensionPoint(request,pointBindings);
            if (point_->size()!=parameters_.size())
                throw Error(1,"A specialization needs one exact number-field coordinate per parameter.");
        }
        const auto conditions=context_.conditions();
        for (const auto& condition:conditions) {
            const auto fraction=read(expressionGraph(context_,condition.expression));
            addDomain(fraction.denominator);
            if (condition.relation=="nonzero") {
                addDomain(fraction.numerator);
                continue;
            }
            if (!isConstant(fraction.numerator)||!isConstant(fraction.denominator))
                throw Error(1,"Algebraic rank cases accept nonzero guards on the real parameters.");
            const auto value=field_.multiply(constantTerm(fraction.numerator),field_.reciprocal(constantTerm(fraction.denominator)));
            const auto sign=field_.realSign(value);
            if (condition.relation=="nonnegative") {
                if (sign<0) throw Error(2,"A constant domain assumption fails at the field embedding.");
            } else if (condition.relation=="positive"||condition.relation=="branch") {
                if (sign<=0) throw Error(2,"A constant domain assumption fails at the field embedding.");
            } else throw Error(1,"Unsupported domain condition in algebraic rank cases.");
        }
        if (context_.approximate()) throw Error(1,"Algebraic rank cases require exact coefficients, guards and points.");
    }

    Json run() {
        if (point_) {
            if (!domainHolds(*point_)) return finish("excluded");
            for (auto& row:matrix_)
                for (auto& entry:row) entry=constant(evaluate(entry,*point_));
        }
        std::vector<Guard> previous;
        for (std::size_t rank=std::min(rows_,columns_);rank>0;--rank) {
            auto candidates=pivots(rank);
            for (const auto& pivot:candidates) {
                if (isConstant(pivot.determinant)) {
                    emit(previous,pivot);
                    return finish(point_?"in_domain":"partitioned");
                }
                auto polynomial=monic(pivot.determinant);
                if (std::ranges::any_of(previous,[&](const Guard& guard){return guard.polynomial==polynomial;}))continue;
                auto guards=previous;
                guards.push_back({true,polynomial});
                emit(guards,pivot);
                previous.push_back({false,std::move(polynomial)});
            }
        }
        emit(previous,Pivot{{},{},constant(Number{1})});
        return finish(point_?"in_domain":"partitioned");
    }

private:
    void readExtensionPoint(const Json& request,std::span<const FieldBinding> bindings) {
        ScalarContext pointContext(false,[&](std::size_t units){context_.tick(units);});
        for(const auto& [name,value]:bindings)pointContext.variable(name);
        const auto supplied=request.value("point_conditions",Json::array());
        if(!supplied.is_array()||supplied.size()>1024)
            throw Error(1,"Invalid exact specialization point conditions.");
        for(const auto& condition:supplied)
            pointContext.condition(condition.at("relation").get<std::string>(),
                                   quadratic_field::parseExact(pointContext,condition.at("expression")));
        point_=readEntries(pointContext,field_,request.at("point"),bindings);
        pointConditions_=field_.verifiedConditions(pointContext,bindings);
    }

    static std::size_t readDimension(const Json& request,const char* name) {
        const auto& value=request.at(name);
        if (!value.is_number_integer()||value<1||value>4)
            throw Error(1,"Algebraic rank cases support one to four matrix rows and columns.");
        return value.get<std::size_t>();
    }

    void addTerm(Poly& polynomial,const Exponents& exponent,const Number& value) {
        context_.tick();
        if (value==Number{})return;
        const auto position=polynomial.find(exponent);
        if (position==polynomial.end()) {
            if (polynomial.size()==maximumTerms)throw Error(7,"An algebraic parameter polynomial exceeds 2048 terms.");
            polynomial.emplace(exponent,value);
            return;
        }
        position->second=field_.add(position->second,value);
        if (position->second==Number{}) polynomial.erase(position);
    }

    Poly sum(Poly result,const Poly& right,bool negate=false) {
        for (const auto& [exponent,value]:right)
            addTerm(result,exponent,negate?field_.negate(value):value);
        return result;
    }

    Poly scale(const Poly& polynomial,const Number& coefficient) {
        Poly result;
        for (const auto& [exponent,value]:polynomial)
            addTerm(result,exponent,field_.multiply(coefficient,value));
        return result;
    }

    Poly multiply(const Poly& left,const Poly& right) {
        Poly result;
        for (const auto& [a,aValue]:left)
            for (const auto& [b,bValue]:right) {
                Exponents exponent{};
                unsigned total=0;
                for (std::size_t index=0;index<parameters_.size();++index) {
                    exponent[index]=a[index]+b[index];
                    total+=exponent[index];
                }
                if (total>maximumParameterDegree)throw Error(7,"An algebraic parameter polynomial exceeds total degree 48.");
                addTerm(result,exponent,field_.multiply(aValue,bValue));
            }
        return result;
    }

    Poly monic(const Poly& polynomial) {
        if (polynomial.empty())return {};
        return scale(polynomial,field_.reciprocal(polynomial.rbegin()->second));
    }

    void addDomain(const Poly& polynomial) {
        if (polynomial.empty()) throw Error(2,"An original denominator vanishes identically in the declared algebraic field.");
        if (isConstant(polynomial))return;
        auto factor=monic(polynomial);
        if (std::find(domain_.begin(),domain_.end(),factor)==domain_.end())domain_.push_back(std::move(factor));
    }

    Fraction normalized(Poly numerator,Poly denominator) {
        if (denominator.empty()) throw Error(2,"An original denominator vanishes identically in the declared algebraic field.");
        if (denominator==constant(Number{1}))return {std::move(numerator),std::move(denominator)};
        const auto inverse=field_.reciprocal(denominator.rbegin()->second);
        return {scale(numerator,inverse),scale(denominator,inverse)};
    }

    Fraction readFraction(const Json& source) {
        return read(expressionGraph(context_,quadratic_field::parseExact(context_,source)));
    }

    Fraction read(const Json& graph) {
        context_.tick();
        const auto one=constant(Number{1});
        const auto& kind=graph.at("kind");
        if (kind=="rational") return {constant(field_.read(graph)),one};
        if (kind=="symbol") {
            const auto& name=graph.at("id").get_ref<const std::string&>();
            if (const auto pos=std::find(parameters_.begin(),parameters_.end(),name);pos!=parameters_.end()) {
                Exponents exponents{};
                exponents[static_cast<std::size_t>(pos-parameters_.begin())]=1;
                return {{{exponents,Number{1}}},one};
            }
            return {constant(field_.read(graph,coefficientBindings_)),one};
        }
        if (kind=="call") {
            const auto& name=graph.at("name");
            const auto& args=graph.at("args");
            if (name=="add"||name=="mul") {
                Fraction result{name=="add"?Poly{}:one,one};
                for (const auto& child:args) {
                    auto input=read(child);
                    if (name=="mul") {
                        result.numerator=multiply(result.numerator,input.numerator);
                        result.denominator=multiply(result.denominator,input.denominator);
                    } else if (result.denominator==input.denominator) {
                        result.numerator=sum(std::move(result.numerator),input.numerator);
                    } else {
                        result.numerator=sum(multiply(result.numerator,input.denominator),
                                             multiply(input.numerator,result.denominator));
                        result.denominator=multiply(result.denominator,input.denominator);
                    }
                }
                return normalized(std::move(result.numerator),std::move(result.denominator));
            }
            if (name=="pow"&&args.size()==2) {
                auto base=read(args.at(0));
                const auto exponent=field_.read(args.at(1),coefficientBindings_);
                const auto power=coefficient(exponent.coefficients,0);
                if (exponent.coefficients.size()>1||denominator(power)!=1||abs(power)>128)
                    throw Error(1,"Algebraic rank powers require exact integral exponents in -128 to 128.");
                int count=power.convert_to<int>();
                if (count<0) {
                    addDomain(base.numerator);
                    std::swap(base.numerator,base.denominator);
                    count=-count;
                }
                Fraction result{one,one};
                while (count>0) {
                    if (count%2!=0) {
                        result.numerator=multiply(result.numerator,base.numerator);
                        result.denominator=multiply(result.denominator,base.denominator);
                    }
                    count/=2;
                    if (count>0) {
                        base.numerator=multiply(base.numerator,base.numerator);
                        base.denominator=multiply(base.denominator,base.denominator);
                    }
                }
                return normalized(std::move(result.numerator),std::move(result.denominator));
            }
        }
        throw Error(1,"Algebraic rank cases accept rational functions in the parameters over the declared number field.");
    }

    std::vector<Poly> clearRow(const std::vector<Fraction>& fractions) {
        const auto one=constant(Number{1});
        std::vector<Poly> factors;
        for (const auto& fraction:fractions) {
            addDomain(fraction.denominator);
            if (fraction.denominator!=one&&std::find(factors.begin(),factors.end(),fraction.denominator)==factors.end())
                factors.push_back(fraction.denominator);
        }
        Poly rowScale=one;
        for (const auto& factor:factors)rowScale=multiply(rowScale,factor);
        std::vector<Poly> result;
        for (const auto& fraction:fractions) {
            Poly multiplier=one;
            for (const auto& factor:factors)
                if (factor!=fraction.denominator)multiplier=multiply(multiplier,factor);
            if (multiply(multiplier,fraction.denominator)!=rowScale)
                throw Error(4,"The algebraic rank row denominator identity failed.");
            result.push_back(multiply(fraction.numerator,multiplier));
        }
        rowScales_.push_back(std::move(rowScale));
        return result;
    }

    Number evaluate(const Poly& polynomial,const std::vector<Number>& point) {
        Number result;
        for (const auto& [exponents,value]:polynomial) {
            auto term=value;
            for (std::size_t i=0;i<point.size();++i)
                for (unsigned power=0;power<exponents[i];++power) {
                    context_.tick();
                    term=field_.multiply(term,point[i]);
                }
            result=field_.add(result,term);
        }
        return result;
    }

    bool domainHolds(const std::vector<Number>& point) {
        for(std::size_t i=0;i<intervals_.size();++i) {
            const auto& [low,high]=intervals_[i];
            if(field_.realSign(field_.add(point[i],field_.negate(low)))<=0||
               field_.realSign(field_.add(high,field_.negate(point[i])))<=0)return false;
        }
        return std::ranges::all_of(domain_,[&](const Poly& poly){return evaluate(poly,point)!=Number{};});
    }

    Poly minor(std::span<const std::size_t> rows,std::span<const std::size_t> columns) {
        context_.tick();
        if (rows.empty())return constant(Number{1});
        bool repeated=false;
        for (std::size_t i=1;i<rows.size();++i)
            repeated=repeated||rows[i]==rows.front()||columns[i]==columns.front();
        if (repeated)return {};
        if (rows.size()==1)return matrix_[rows.front()][columns.front()];
        Poly result;
        for (std::size_t j=0;j<columns.size();++j) {
            const auto& entry=matrix_[rows.front()][columns[j]];
            if (entry.empty())continue;
            Indices rest(columns.begin(),columns.end());
            rest.erase(rest.begin()+static_cast<std::ptrdiff_t>(j));
            result=sum(std::move(result),multiply(entry,minor(rows.subspan(1),rest)),j%2!=0);
        }
        return result;
    }

    std::vector<Pivot> pivots(std::size_t rank) {
        std::vector<Pivot> result;
        const auto rowSets=subsets(rows_,rank);
        const auto columnSets=subsets(columns_,rank);
        for (const auto& rows:rowSets)
            for (const auto& columns:columnSets) {
                auto determinant=minor(rows,columns);
                if (determinant.empty())continue;
                if (isConstant(determinant))return {{rows,columns,std::move(determinant)}};
                result.push_back({rows,columns,std::move(determinant)});
            }
        return result;
    }

    std::pair<std::vector<Poly>,std::vector<Poly>> cramer(const Pivot& pivot,std::size_t replaced,bool kernel) {
        std::vector<Poly> numerators(columns_);
        if (kernel)numerators[replaced]=pivot.determinant;
        for (std::size_t i=0;i<pivot.columns.size();++i) {
            auto modified=pivot.columns;
            modified[i]=replaced;
            auto value=minor(pivot.rows,modified);
            numerators[pivot.columns[i]]=kernel?scale(value,Number{-1}):std::move(value);
        }
        auto extendedColumns=pivot.columns;
        extendedColumns.push_back(replaced);
        std::vector<Poly> residuals;
        for (std::size_t row=0;row<rows_;++row) {
            auto remainder=kernel?Poly{}:multiply(pivot.determinant,matrix_[row][replaced]);
            for (std::size_t j=0;j<columns_;++j)
                remainder=sum(std::move(remainder),multiply(matrix_[row][j],numerators[j]),!kernel);
            auto extendedRows=pivot.rows;
            extendedRows.push_back(row);
            if (remainder!=minor(extendedRows,extendedColumns))
                throw Error(4,"An algebraic rank Cramer chart failed its exact residual identity.");
            residuals.push_back(std::move(remainder));
        }
        return {std::move(numerators),std::move(residuals)};
    }

    Univariate univariate(const Poly& polynomial,std::size_t axis) {
        Univariate result;
        for (const auto& [exponents,value]:polynomial) {
            if(result.size()<=exponents[axis])result.resize(exponents[axis]+1);
            result[exponents[axis]]=value;
        }
        return result;
    }

    std::pair<Univariate,Univariate> divide(Univariate dividend,const Univariate& divisor) {
        if (divisor.empty())throw Error(4,"Internal exact polynomial division received a zero divisor.");
        if (dividend.size()<divisor.size())return {{},std::move(dividend)};
        Univariate quotient(dividend.size()-divisor.size()+1);
        const auto inverse=field_.reciprocal(divisor.back());
        while (dividend.size()>=divisor.size()) {
            const auto degree=dividend.size()-divisor.size();
            const auto factor=field_.multiply(dividend.back(),inverse);
            quotient[degree]=factor;
            for (std::size_t i=0;i<divisor.size();++i) {
                context_.tick();
                auto& target=dividend[degree+i];
                target=field_.add(target,field_.negate(field_.multiply(factor,divisor[i])));
            }
            trim(dividend);
        }
        trim(quotient);
        return {std::move(quotient),std::move(dividend)};
    }

    Univariate gcd(Univariate left,Univariate right) {
        while (!right.empty()) {
            auto tail=divide(std::move(left),right).second;
            left=std::move(right);
            right=std::move(tail);
        }
        return left;
    }

    Univariate derivative(const Univariate& polynomial) {
        Univariate result;
        for (std::size_t i=1;i<polynomial.size();++i)
            result.push_back(field_.multiply(polynomial[i],Number{static_cast<int>(i)}));
        trim(result);
        return result;
    }

    Univariate exactQuotient(const Univariate& dividend,const Univariate& divisor) {
        auto [quotient,remainder]=divide(dividend,divisor);
        if (!remainder.empty())throw Error(4,"Algebraic Sturm factor removal left a nonzero remainder.");
        return quotient;
    }

    Number at(const Univariate& polynomial,const Number& point) {
        Number value;
        for(auto term=polynomial.rbegin();term!=polynomial.rend();++term) {
            context_.tick();
            value=field_.add(field_.multiply(value,point),*term);
        }
        return value;
    }

    std::size_t realRoots(Univariate polynomial,std::size_t axis) {
        const auto* range=intervals_.empty()?nullptr:&intervals_[axis];
        if(range) {
            for(const auto* endpoint:{&range->first,&range->second}) {
                if(at(polynomial,*endpoint)==Number{})
                    polynomial=exactQuotient(polynomial,{field_.negate(*endpoint),Number{1}});
            }
            if(polynomial.size()<=1)return 0;
        }
        auto next=derivative(polynomial);
        int pastPositive=0,pastNegative=0;
        std::size_t positive=0,negative=0;
        while (!polynomial.empty()) {
            const auto leading=field_.realSign(polynomial.back());
            const auto sign=range?field_.realSign(at(polynomial,range->second)):leading;
            const auto opposite=range?field_.realSign(at(polynomial,range->first)):
                polynomial.size()%2==0?-leading:leading;
            if(sign!=0) {
                positive+=pastPositive!=0&&pastPositive!=sign;
                pastPositive=sign;
            }
            if(opposite!=0) {
                negative+=pastNegative!=0&&pastNegative!=opposite;
                pastNegative=opposite;
            }
            if (next.empty())break;
            auto remainder=divide(std::move(polynomial),next).second;
            for (auto& value:remainder)value=field_.negate(value);
            polynomial=std::move(next);
            next=std::move(remainder);
        }
        if (negative<positive)throw Error(4,"The ordered algebraic Sturm variation count is inconsistent.");
        return negative-positive;
    }

    // A univariate condition has a unique axis. Constants impose either
    // no restriction or an immediate contradiction. Coupled conditions are
    // preserved for the exact witness check instead of assuming independence.
    std::size_t supportAxis(const Poly& polynomial) const {
        auto axis=parameters_.size();
        for(const auto& [powers,coefficient]:polynomial) {
            (void)coefficient;
            for(std::size_t i=0;i<parameters_.size();++i) {
                if(powers[i]==0)continue;
                if(axis<parameters_.size()&&axis!=i)return parameters_.size();
                axis=i;
            }
        }
        return axis;
    }

    std::optional<std::size_t> univariateRoots(const std::vector<const Guard*>& guards,std::size_t axis) {
        Univariate common;
        for(const auto* guard:guards) {
            if(guard->nonzero)continue;
            auto polynomial=univariate(guard->polynomial,axis);
            common=common.empty()?std::move(polynomial):gcd(std::move(common),std::move(polynomial));
        }
        // Every nonempty open interval still contains points after removing
        // finitely many zeros of nonzero univariate polynomials.
        if(common.empty())return {};
        if(common.size()==1)return 0;
        common=exactQuotient(common,gcd(common,derivative(common)));
        const auto remove=[&](const Poly& polynomial) {
            common=exactQuotient(common,gcd(common,univariate(polynomial,axis)));
        };
        for(const auto* guard:guards)
            if(guard->nonzero)remove(guard->polynomial);
        return common.size()<=1?0:realRoots(std::move(common),axis);
    }

    std::optional<Poly> divideByAxis(const Poly& polynomial,const Poly& divisor,std::size_t axis) {
        std::map<Exponents,Univariate> coefficients;
        for(const auto& [powers,value]:polynomial) {
            auto other=powers;
            other[axis]=0;
            auto& line=coefficients[other];
            if(line.size()<=powers[axis])line.resize(powers[axis]+1);
            line[powers[axis]]=value;
        }
        const auto factor=univariate(divisor,axis);
        Poly result;
        for(auto& [other,line]:coefficients) {
            auto [quotient,remainder]=divide(std::move(line),factor);
            if(!remainder.empty())return std::nullopt;
            for(std::size_t i=0;i<quotient.size();++i) {
                if(quotient[i]==Number{})continue;
                auto powers=other;
                powers[axis]=static_cast<unsigned>(i);
                result.emplace(powers,std::move(quotient[i]));
            }
        }
        return result;
    }

    std::optional<Json> separatedFeasibility(const std::vector<Guard>& guards) {
        const auto count=parameters_.size();
        std::vector<Guard> reduced=guards;
        for(const auto& pole:domain_)reduced.push_back({true,pole});
        // Along a chart, an already excluded factor may be cancelled from
        // another test. A known zero factor forces the product to zero.
        for(auto& guard:reduced) {
            if(isConstant(guard.polynomial)||supportAxis(guard.polynomial)!=count)continue;
            for(const auto& known:guards) {
                if(isConstant(known.polynomial))continue;
                const auto axis=supportAxis(known.polynomial);
                if(axis==count)continue;
                while(auto quotient=divideByAxis(guard.polynomial,known.polynomial,axis)) {
                    if(!known.nonzero) {
                        if(guard.nonzero)return Json();
                        guard.polynomial.clear();
                        break;
                    }
                    guard.polynomial=std::move(*quotient);
                    if(isConstant(guard.polynomial))break;
                }
                if(isConstant(guard.polynomial))break;
            }
        }

        std::vector<std::vector<const Guard*>> separated(count);
        bool coupled=false;
        for(const auto& guard:reduced) {
            if(isConstant(guard.polynomial)) {
                if(guard.nonzero==guard.polynomial.empty())return Json();
                continue;
            }
            const auto axis=supportAxis(guard.polynomial);
            if(axis==count)coupled=true;
            else separated[axis].push_back(&guard);
        }
        auto counts=Json::array();
        for(std::size_t axis=0;axis<count;++axis) {
            const auto roots=univariateRoots(separated[axis],axis);
            if(roots&&*roots==0)return Json();
            counts.push_back(roots?Json(*roots):Json());
        }
        if(coupled)return std::nullopt;
        const bool finite=count==1&&!counts.front().is_null();
        const auto method=count==1?(finite?"ordered_number_field_sturm":
            (intervals_.empty()?"real_line_less_finite_exclusions":"real_open_interval_less_finite_exclusions")):
            "independent_ordered_number_field_sturm";
        Json result={{"feasibility","proved_nonempty"},{"feasibility_evidence",method}};
        if(finite)result["feasible_real_root_count"]=counts.front();
        if(count>1)result["feasible_real_axis_root_counts"]=std::move(counts);
        return result;
    }

    std::optional<Json> coupledFeasibility(const std::vector<Guard>& guards) {
        // Lift the selected coefficient-field generator to a real variable.
        // The irreducible equation and isolating interval fix its embedding
        // while the rational solver studies the two parameter coordinates.
        if(parameters_.size()!=2||field_.degree()>6||guards.size()+domain_.size()>12)
            return std::nullopt;
        const auto descriptor=field_.metadata();
        const auto generator=descriptor.at("generator").get<std::string>();
        const auto isolation=descriptor.at("isolating_interval").get<std::array<std::string,2>>();
        std::string modulus="0";
        for(auto coefficient=field_.modulus().rbegin();coefficient!=field_.modulus().rend();++coefficient)
            modulus="(("+modulus+")*"+generator+"+("+coefficient->str()+"))";
        auto clauses=Json::array();
        const auto add=[&](std::string_view relation,std::string polynomial) {
            clauses.push_back({{"op",relation},{"slot",{{"entry",std::move(polynomial)},{"guards",Json::array()}}}});
        };
        add("eq",std::move(modulus));
        add("gt",generator+"-("+isolation[0]+")");
        add("gt","("+isolation[1]+")-"+generator);
        for(std::size_t i=0;i<intervals_.size();++i) {
            const auto& [lower,upper]=intervals_[i];
            add("gt",parameters_[i]+"-("+field_.source(lower)+")");
            add("gt","("+field_.source(upper)+")-"+parameters_[i]);
        }
        for(const auto& guard:guards)
            add(guard.nonzero?"ne":"eq",source(guard.polynomial,false));
        for(const auto& pole:domain_)add("ne",source(pole,false));

        struct LocalProjectionLimit {};
        try {
            std::size_t allowance=800000;
            ScalarContext proofContext(false,[&](std::size_t units) {
                if(units>allowance)throw LocalProjectionLimit{};
                allowance-=units;
                context_.tick(units);
            });
            const Json condition={{"op","and"},{"operands",std::move(clauses)}};
            auto proof=executePolynomials(proofContext,{{"condition",condition}},"symbolic_condition_feasibility");
            if(!proof)return std::nullopt;
            if(proof->at("status")=="contradictory")return Json();
            if(proof->at("status")!="feasible")return std::nullopt;
            return Json{{"feasibility","proved_nonempty"},{"feasibility_evidence","exact_embedding_lift"},
                {"feasibility_certificate",{{"method",proof->at("evidence")},{"witness",proof->at("witness")}}}};
        } catch(const LocalProjectionLimit&) {
            return std::nullopt;
        }
    }

    Json feasibility(const std::vector<Guard>& guards) {
        if (point_)return {{"feasibility","proved_nonempty"},{"feasibility_evidence","substituted_exact_field_point"}};
        for (const auto& guard:guards)
            if (isConstant(guard.polynomial)&&guard.nonzero==guard.polynomial.empty())return {};
        if(auto separated=separatedFeasibility(guards))return std::move(*separated);
        if(std::ranges::all_of(guards,[](const Guard& guard){return guard.nonzero;}))
            return {{"feasibility","proved_nonempty"},{"feasibility_evidence",
                intervals_.empty()?"real_affine_space_less_finite_proper_polynomial_loci":
                    "open_parameter_box_less_finite_proper_polynomial_loci"}};
        const auto holds=[&](const std::vector<Number>& point) {
            return domainHolds(point)&&std::ranges::all_of(guards,[&](const Guard& guard) {
                return guard.nonzero==(evaluate(guard.polynomial,point)!=Number{});
            });
        };
        for (const int value:{0,1,-1,2,-2}) {
            if (holds(std::vector<Number>(parameters_.size(),Number{value})))
                return {{"feasibility","proved_nonempty"},{"feasibility_evidence","exact_rational_witness"},
                        {"rational_witness",std::vector<std::string>(parameters_.size(),std::to_string(value))}};
        }
        std::vector<Number> probe(parameters_.size());
        for (std::size_t axis=0;axis<probe.size();++axis) {
            for (const int value:{1,-1,2,-2}) {
                probe[axis]=Number{value};
                if (holds(probe)) {
                    auto witness=std::vector<std::string>(probe.size(),"0");
                    witness[axis]=std::to_string(value);
                    return {{"feasibility","proved_nonempty"},{"feasibility_evidence","exact_rational_witness"},
                            {"rational_witness",std::move(witness)}};
                }
            }
            probe[axis]=Number{};
        }
        const auto algebraicWitness=[&](const std::vector<Number>& witness) {
            auto values=Json::array();
            for (const auto& value:witness) values.push_back(field_.source(value));
            return Json{{"feasibility","proved_nonempty"},{"feasibility_evidence","exact_number_field_witness"},
                        {"algebraic_witness",std::move(values)}};
        };
        const Number generator{Polynomial{0,1}};
        for (const auto& value:{generator,field_.negate(generator)}) {
            const auto diagonal=std::vector<Number>(parameters_.size(),value);
            if (holds(diagonal))return algebraicWitness(diagonal);
            for (std::size_t axis=0;axis<probe.size();++axis) {
                probe[axis]=value;
                if (holds(probe))return algebraicWitness(probe);
                probe[axis]=Number{};
            }
        }
        // An affine slice can construct a number-field witness even when
        // a complete semialgebraic projection would exceed its budget.
        std::vector<Number> center(parameters_.size(),Number{1});
        for(std::size_t i=0;i<intervals_.size();++i)
            center[i]=field_.multiply(field_.add(intervals_[i].first,intervals_[i].second),
                                      Number{Polynomial{Rational(1)/2}});
        for(const auto& guard:guards) {
            if(guard.nonzero||isConstant(guard.polynomial))continue;
            auto candidate=center;
            for(std::size_t axis=0;axis<candidate.size();++axis) {
                if(std::ranges::any_of(guard.polynomial,[&](const auto& term){return term.first[axis]>1;}))
                    continue;
                candidate[axis]=Number{};
                const auto constantValue=evaluate(guard.polynomial,candidate);
                candidate[axis]=Number{1};
                const auto slope=field_.add(evaluate(guard.polynomial,candidate),field_.negate(constantValue));
                if(slope!=Number{}) {
                    candidate[axis]=field_.multiply(field_.negate(constantValue),field_.reciprocal(slope));
                    if(holds(candidate))return algebraicWitness(candidate);
                }
                candidate[axis]=center[axis];
            }
        }
        if(auto coupled=coupledFeasibility(guards))return std::move(*coupled);
        return {{"feasibility","unresolved"}};
    }

    void emit(const std::vector<Guard>& guards,const Pivot& pivot) {
        if (feasibility(guards).is_null())return;
        Json kernel=Json::array();
        for (std::size_t column=0;column<columns_;++column) {
            if (std::binary_search(pivot.columns.begin(),pivot.columns.end(),column))continue;
            kernel.push_back(storeColumn(cramer(pivot,column,true).first,pivot.determinant));
        }
        if (!hasRhs_) {
            branch(guards,pivot,kernel,"homogeneous");
            return;
        }

        const auto [particular,remainder]=cramer(pivot,columns_,false);
        auto compatible=guards;
        for (const auto& entry:remainder) {
            if (entry.empty())continue;
            if (isConstant(entry)) {
                branch(compatible,pivot,kernel,"inconsistent");
                return;
            }
            auto polynomial=monic(entry);
            const auto prior=std::find_if(compatible.begin(),compatible.end(),[&](const Guard& guard) {
                return guard.polynomial==polynomial;
            });
            if (prior!=compatible.end()) {
                if (!prior->nonzero)continue;
                branch(compatible,pivot,kernel,"inconsistent");
                return;
            }
            compatible.push_back({true,polynomial});
            branch(compatible,pivot,kernel,"inconsistent");
            compatible.back().nonzero=false;
        }
        branch(compatible,pivot,kernel,"consistent",&particular);
    }

    std::size_t storeColumn(std::vector<Poly> column,const Poly& denominator) {
        if (solutions_.size()==768)throw Error(7,"Algebraic rank charts exceed 768 solution columns.");
        if (point_) {
            const auto inverse=field_.reciprocal(constantTerm(denominator));
            for (auto& entry:column)entry=scale(entry,inverse);
        }
        solutions_.push_back(std::move(column));
        return solutions_.size();
    }

    std::string source(const Poly& polynomial,bool retain=true) {
        std::string result;
        for (const auto& [exponents,value]:polynomial) {
            if (!result.empty())result+="+";
            result+="("+field_.source(value)+")";
            for (std::size_t i=0;i<parameters_.size();++i) {
                if (exponents[i]==0)continue;
                result+="*"+parameters_[i];
                if (exponents[i]>1)result+="^"+std::to_string(exponents[i]);
            }
        }
        if (result.empty())result="0";
        if (result.size()>maximumReportBytes-sourceBytes_)
            throw Error(7,"Algebraic rank report exceeds its symbolic source budget.");
        if(retain)sourceBytes_+=result.size();
        return result;
    }

    Json renderedGuard(const Guard& guard) {
        auto expression=source(guard.polynomial);
        const auto display=context_.parse(expression);
        return {{"relation",guard.nonzero?"nonzero":"zero"},{"expression",std::move(expression)},
                {"text",context_.plain(display,displayNames_)},{"latex",context_.latex(display,displayNames_)}};
    }

    void branch(const std::vector<Guard>& guards,const Pivot& pivot,const Json& kernel,
                std::string_view system,const std::vector<Poly>* particular=nullptr) {
        const auto evidence=feasibility(guards);
        if (evidence.is_null())return;
        if (branches_.size()==256)throw Error(7,"Algebraic rank charts exceed 256 cases.");
        const auto rank=pivot.columns.size();
        const auto denominator=source(pivot.determinant);
        auto conditions=Json::array();
        for (const auto& condition:guards)conditions.push_back(renderedGuard(condition));
        auto result=Json{{"rank",rank},{"nullity",columns_-rank},{"system",system},{"conditions",std::move(conditions)},
            {"augmented_rank",hasRhs_?static_cast<int>(rank+static_cast<std::size_t>(system=="inconsistent")):-1},
            {"pivot_rows",oneBased(pivot.rows)},{"pivot_columns",oneBased(pivot.columns)},{"pivot_determinant",denominator},
            {"kernel_columns",kernel},{"kernel_free_coordinate_scale",point_?"1":denominator}};
        result["summary"]="Rank "+std::to_string(rank)+", nullity "+std::to_string(columns_-rank);
        if (hasRhs_)result["summary"]=result["summary"].get<std::string>()+", "+std::string(system);
        result.update(evidence);
        if (particular) {
            result["particular_column"]=storeColumn(*particular,pivot.determinant);
            result["particular_denominator"]=point_?"1":denominator;
        }
        branches_.push_back(std::move(result));
    }

    Json finish(std::string_view domainStatus) {
        auto result=field_.metadata();
        auto entries=Json::array();
        for (std::size_t row=0;row<columns_;++row)
            for (const auto& column:solutions_)entries.push_back(source(column[row]));
        auto domain=Json::array(),rowMultipliers=Json::array(),point=Json::array(),intervals=Json::array();
        for (const auto& guard:domain_)domain.push_back(renderedGuard({true,guard}));
        for(std::size_t i=0;i<intervals_.size();++i)
            intervals.push_back({{"parameter",parameters_[i]},{"lower",field_.source(intervals_[i].first)},
                {"upper",field_.source(intervals_[i].second)},{"endpoints","excluded"}});
        for (const auto& multiplier:rowScales_)rowMultipliers.push_back(source(multiplier));
        if (point_)
            for (const auto& coordinate:*point_)point.push_back(field_.source(coordinate));
        const auto unresolved=std::count_if(branches_.begin(),branches_.end(),[](const auto& branch) {
            return branch.at("feasibility")=="unresolved";
        });
        int generic=-1,specialized=-1;
        if (!branches_.empty()) {
            if (point_)specialized=branches_.front().at("rank").get<int>();
            else generic=branches_.front().at("rank").get<int>();
        }
        result.update({{"entries",std::move(entries)},{"rows",columns_},{"columns",solutions_.size()},
            {"parameters",parameters_},{"conditions",Json::array()},{"execution","completed"},
            {"representation","exact_algebraic_determinantal_charts"},{"coefficient_domain","Q(a)(parameters)"},
            {"verification","exact_determinantal_identity_checked"},{"evidence","exact_determinantal_identity_checked"},
            {"coverage","complete_for_declared_scope"},{"domain_status",domainStatus},{"input_domain",std::move(domain)},
            {"parameter_intervals",std::move(intervals)},
            {"generic_rank",generic},{"specialized_rank",specialized},{"specialized_system",
                point_&&!branches_.empty()?branches_.front().at("system").get<std::string>():""},
            {"specialization",std::move(point)},{"case_count",branches_.size()},{"unresolved_feasibility_count",unresolved},
            {"cases",std::move(branches_)},{"row_multipliers",{{"entries",std::move(rowMultipliers)},{"rows",rows_},{"columns",1}}},
            {"text","Exact algebraic determinantal charts. Apply the input domain and the guards of the selected case."},
            {"latex","\\text{Exact algebraic determinantal charts. Apply the input and case guards.}"}});
        if(!coefficientBindings_.empty())result["verified_point_conditions"]=pointConditions_;
        return result;
    }

    ScalarContext& context_;
    Field& field_;
    std::size_t rows_,columns_;
    bool hasRhs_;
    Names displayNames_;
    std::span<const FieldBinding> coefficientBindings_;
    Json pointConditions_=Json::array();
    std::vector<std::string> parameters_;
    Matrix matrix_;
    std::vector<Poly> domain_,rowScales_;
    std::vector<std::pair<Number,Number>> intervals_;
    std::optional<std::vector<Number>> point_;
    std::vector<std::vector<Poly>> solutions_;
    Json branches_=Json::array();
    std::size_t sourceBytes_=0;
};

} // namespace algebraic_system_cases
