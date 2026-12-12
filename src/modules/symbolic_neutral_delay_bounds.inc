namespace neutral_delay_bounds {

struct Interval {
    Rational lower,upper;
};

Interval point(const Rational& value) {return {value,value};}

Interval hull(const Interval& a,const Interval& b) {
    return {std::min(a.lower,b.lower),std::max(a.upper,b.upper)};
}

// All rounded bounds are obtained by exact rational floor or ceiling.
class IntervalArithmetic {
public:
    IntervalArithmetic(ScalarContext& context,unsigned bits)
        : context_(context),scale_(Integer(1)<<bits),bits_(bits),round_(bits!=0) {}

    Interval enclose(Interval input) const {
        context_.tick();
        if(round_) {
            input.lower=roundBound(input.lower,false);
            input.upper=roundBound(input.upper,true);
        }
        checkCoefficient(input.lower);
        checkCoefficient(input.upper);
        return input;
    }

    Interval multiply(const Interval& a,const Interval& b) const {
        const std::array<Rational,4> endpoints{
            a.lower*b.lower,a.lower*b.upper,a.upper*b.lower,a.upper*b.upper};
        const auto [low,high]=std::ranges::minmax_element(endpoints);
        return enclose({*low,*high});
    }

    Interval add(const Interval& a,const Interval& b) const {
        return enclose({a.lower+b.lower,a.upper+b.upper});
    }

    std::optional<Interval> divide(const Interval& numerator,const Interval& denominator) const {
        if(denominator.lower<=0&&denominator.upper>=0)return {};
        if(denominator.lower==1&&denominator.upper==1)return numerator;
        if(numerator.lower==numerator.upper&&denominator.lower==denominator.upper) {
            const Rational quotient=numerator.lower/denominator.lower;
            checkCoefficient(quotient);
            return point(quotient);
        }
        return multiply(numerator,{Rational(1)/denominator.upper,Rational(1)/denominator.lower});
    }

    Interval evaluate(const Polynomial& polynomial,std::span<const Interval> box) const {
        if(polynomial.empty())return point(0);
        if(polynomial.size()==1&&degree(polynomial.begin()->first)==0)
            return point(polynomial.begin()->second);
        auto range=point(0);
        for(const auto& [powers,coefficient]:polynomial) {
            context_.tick();
            auto term=point(coefficient);
            for(std::size_t i=0;i<box.size();++i)
                if(powers[i])term=multiply(term,power(box[i],powers[i]));
            range=add(range,term);
        }
        return range;
    }

    Interval elementary(std::string_view name,const Interval& input) const {
        if(input.lower==0&&input.upper==0)return point(name=="sin"?0:1);
        const std::string variable="penta_neutral_range_argument";
        const auto report=executeFlint(context_,
            {{"entries",Json::array({std::string(name)+"("+variable+")"})},
             {"variables",Json::array({variable})},{"lower",Json::array({input.lower.str()})},
             {"upper",Json::array({input.upper.str()})},{"bits",std::max(64u,bits_+24)}},
             "certify_range");
        if(!report||report->value("execution",std::string{})=="unavailable_provider")
            throw Error(4,"Analytic neutral-delay bounds require the optional FLINT Arb module.");
        if(report->value("outcome",std::string{})!="enclosed")
            throw Error(7,"An analytic neutral-delay range could not be enclosed.");
        const auto endpoint=[](const Json& entry) {
            const Integer exponent(entry.at("exponent2").get<std::string>());
            if(exponent < -12000 || exponent > 12000)
                throw Error(7,"An analytic interval endpoint exceeds the scalar exponent limit.");
            const auto shift=exponent.convert_to<int>();
            const Integer mantissa(entry.at("mantissa").get<std::string>());
            return shift>=0?Rational(Integer(mantissa<<shift)):
                Rational(mantissa)/(Integer(1)<<-shift);
        };
        const auto& bounds=report->at("bounds");
        return enclose({endpoint(bounds.at(0)),endpoint(bounds.at(1))});
    }

    Interval power(Interval value,unsigned exponent) const {
        auto result=point(1);
        while(exponent) {
            context_.tick();
            if(exponent%2)result=multiply(result,value);
            exponent/=2;
            if(exponent) {
                const Rational a=value.lower*value.lower,b=value.upper*value.upper;
                const auto minimum=value.lower<=0&&value.upper>=0?Rational(0):std::min(a,b);
                value=enclose({minimum,std::max(a,b)});
            }
        }
        return result;
    }

private:
    Rational roundBound(const Rational& value,bool upper) const {
        const Integer n=numerator(value)*scale_;
        const auto d=denominator(value);
        Integer units=n/d;
        if(n%d!=0) {
            if(upper&&n>0)++units;
            if(!upper&&n<0)--units;
        }
        if(units==0)return Rational(0);
        return Rational(units)/scale_;
    }

    ScalarContext& context_;
    Integer scale_;
    unsigned bits_;
    bool round_;
};

// Rational polynomial expressions with a larger symbol support use the
// original expression tree instead of the fixed-width exact polynomial ring.
enum class DenseOperator { constant, coordinate, sum, product, negate, power, exponential, sine, cosine };

struct DenseExpression {
    DenseOperator operation=DenseOperator::constant;
    Rational value=0;
    std::size_t coordinate=0;
    unsigned exponent=0,degreeBound=0;
    std::vector<DenseExpression> operands;

    Interval range(const IntervalArithmetic& arithmetic,std::span<const Interval> box) const {
        switch(operation) {
        case DenseOperator::constant: return point(value);
        case DenseOperator::coordinate: return box[coordinate];
        case DenseOperator::negate: {
            const auto operand=operands.front().range(arithmetic,box);
            return {-operand.upper,-operand.lower};
        }
        case DenseOperator::power: return arithmetic.power(operands.front().range(arithmetic,box),exponent);
        case DenseOperator::exponential:
        case DenseOperator::sine:
        case DenseOperator::cosine: {
            const auto* name=operation==DenseOperator::exponential?"exp":
                operation==DenseOperator::sine?"sin":"cos";
            return arithmetic.elementary(name,operands.front().range(arithmetic,box));
        }
        case DenseOperator::sum: {
            auto sum=point(0);
            for(const auto& term:operands)sum=arithmetic.add(sum,term.range(arithmetic,box));
            return sum;
        }
        case DenseOperator::product: {
            auto product=point(1);
            for(const auto& factor:operands)product=arithmetic.multiply(product,factor.range(arithmetic,box));
            return product;
        }
        }
        throw Error(4,"An invalid interval operation reached a dense neutral expression.");
    }
};

Rational denseRational(const Json& graph) {
    if(graph.at("kind")!="rational")
        throw Error(1,"Dense neutral expressions require exact rational coefficients and integral powers.");
    const Rational result=Rational(graph.at("numerator").get<std::string>())/
        Rational(graph.at("denominator").get<std::string>());
    checkCoefficient(result);
    return result;
}

bool hasElementary(const Json& graph) {
    if(graph.at("kind")!="call")return false;
    const auto& name=graph.at("name");
    const auto& arguments=graph.at("args");
    return name=="exp"||name=="sin"||name=="cos"||std::ranges::any_of(arguments,hasElementary);
}

DenseExpression denseExpression(ScalarContext& context,const Json& graph,const std::vector<std::string>& symbols,
                                bool analytic=false) {
    context.tick();
    DenseExpression result;
    const auto& kind=graph.at("kind");
    if(kind=="rational") {
        result.value=denseRational(graph);
        return result;
    }
    if(kind=="symbol") {
        const auto axis=std::ranges::find(symbols,graph.at("id").get<std::string>());
        if(axis==symbols.end())throw Error(1,"A dense neutral expression uses an undeclared symbol.");
        result.operation=DenseOperator::coordinate;
        result.coordinate=static_cast<std::size_t>(axis-symbols.begin());
        result.degreeBound=1;
        return result;
    }
    if(kind!="call")throw Error(1,"Dense neutral expressions must be rational polynomials.");
    const auto& operation=graph.at("name");
    const auto& args=graph.at("args");
    if(operation=="pow"&&args.size()==2) {
        const auto power=denseRational(args.at(1));
        if(denominator(power)!=1||power<0||power>maxDegree)
            throw Error(1,"Dense neutral polynomial powers must be nonnegative integers through 128.");
        result.operation=DenseOperator::power;
        result.exponent=numerator(power).convert_to<unsigned>();
        result.operands.push_back(denseExpression(context,args.at(0),symbols,analytic));
        result.degreeBound=result.operands[0].degreeBound*result.exponent;
    } else if(analytic&&args.size()==1&&(operation=="exp"||operation=="sin"||operation=="cos")) {
        result.operation=operation=="exp"?DenseOperator::exponential:
            operation=="sin"?DenseOperator::sine:DenseOperator::cosine;
        result.operands.push_back(denseExpression(context,args.front(),symbols,true));
        result.degreeBound=result.operands.front().degreeBound;
    } else if((operation=="neg"&&args.size()==1)||((operation=="add"||operation=="mul")&&!args.empty())) {
        result.operation=operation=="neg"?DenseOperator::negate:
            operation=="add"?DenseOperator::sum:DenseOperator::product;
        for(const auto& arg:args) {
            result.operands.push_back(denseExpression(context,arg,symbols,analytic));
            const auto degree=result.operands.back().degreeBound;
            result.degreeBound=result.operation==DenseOperator::product?
                result.degreeBound+degree:std::max(result.degreeBound,degree);
            if(result.degreeBound>maxDegree)break;
        }
    } else throw Error(1,"Use polynomials, or analytic elementary expressions with exp, sin and cos, and explicit denominators.");
    if(result.degreeBound>maxDegree)
        throw Error(7,"A dense neutral polynomial exceeds its degree bound of 128.");
    return result;
}

struct DenseFraction {
    DenseExpression numerator,denominator;

    std::optional<Interval> range(const IntervalArithmetic& arithmetic,std::span<const Interval> box) const {
        return arithmetic.divide(numerator.range(arithmetic,box),denominator.range(arithmetic,box));
    }
};

struct Function {
    Polynomial numerator,denominator;
    std::vector<std::size_t> axes;
    std::optional<DenseFraction> dense=std::nullopt;
    Expr analyticNumerator={},analyticDenominator={};

    std::optional<Interval> range(const IntervalArithmetic& arithmetic,std::span<const Interval> box) const {
        if(dense)return dense->range(arithmetic,box);
        std::array<Interval,maxVariables> selected;
        for(std::size_t i=0;i<axes.size();++i)selected[i]=box[axes[i]];
        const auto inputs=std::span(selected).first(axes.size());
        return arithmetic.divide(arithmetic.evaluate(numerator,inputs),arithmetic.evaluate(denominator,inputs));
    }
};

struct Lag {
    Function delay,argument;
};

void collectAxes(const Json& graph,const std::vector<std::string>& symbols,std::set<std::size_t>& axes) {
    if(graph.at("kind")=="symbol") {
        const auto name=graph.at("id").get<std::string>();
        const auto found=std::find(symbols.begin(),symbols.end(),name);
        if(found==symbols.end())throw Error(1,"A neutral delay expression uses an undeclared symbol.");
        axes.insert(static_cast<std::size_t>(found-symbols.begin()));
    }
    if(graph.contains("args"))
        for(const auto& child:graph.at("args"))collectAxes(child,symbols,axes);
}

std::optional<Ring> localRing(Ring& parser,const Json& top,const Json& bottom,const std::vector<std::string>& symbols,
                              std::size_t requiredAxis,std::vector<std::size_t>& axes) {
    std::set<std::size_t> active;
    collectAxes(top,symbols,active);
    collectAxes(bottom,symbols,active);
    if(requiredAxis<symbols.size())active.insert(requiredAxis);
    if(active.empty())active.insert(0);
    if(active.size()>maxVariables)return {};
    axes.assign(active.begin(),active.end());
    std::vector<std::string> ids;
    for(const auto axis:axes)ids.push_back(symbols[axis]);
    return Ring(parser.context,{{"variables",ids}});
}

Function makeFunction(Ring& parser,const Json& numerator,const Json& denominator,
                      const std::vector<std::string>& symbols,bool analytic) {
    const auto top=parser.graph(numerator),bottom=parser.graph(denominator);
    if(analytic&&(hasElementary(top)||hasElementary(bottom)))
        return {{},{},{},DenseFraction{denseExpression(parser.context,top,symbols,true),
                                       denseExpression(parser.context,bottom,symbols,true)}};
    std::vector<std::size_t> axes;
    auto ring=localRing(parser,top,bottom,symbols,symbols.size(),axes);
    if(ring)return {ring->fromGraph(top),ring->fromGraph(bottom),std::move(axes)};
    return {{},{},{},DenseFraction{denseExpression(parser.context,top,symbols),
                                   denseExpression(parser.context,bottom,symbols)}};
}

Lag makeLag(Ring& parser,const Json& numerator,const Json& denominator,
            const std::vector<std::string>& symbols,bool analytic) {
    const auto top=parser.graph(numerator),bottom=parser.graph(denominator);
    std::vector<std::size_t> axes;
    const bool elementary=analytic&&(hasElementary(top)||hasElementary(bottom));
    auto ring=elementary?std::optional<Ring>{}:localRing(parser,top,bottom,symbols,symbols.size()-1,axes);
    if(ring) {
        const auto n=ring->fromGraph(top),d=ring->fromGraph(bottom);
        auto argument=ring->multiply(ring->polynomial(symbols.back()),d);
        ring->addScaled(argument,n,{},-1);
        return {{n,d,axes},{std::move(argument),d,std::move(axes)}};
    }
    auto n=denseExpression(parser.context,top,symbols,elementary);
    auto d=denseExpression(parser.context,bottom,symbols,elementary);
    if(d.degreeBound==maxDegree)
        throw Error(7,"A dense delayed argument exceeds its degree bound of 128.");
    DenseExpression clock,product,opposite,argument;
    clock.operation=DenseOperator::coordinate;
    clock.coordinate=symbols.size()-1;
    product.operation=DenseOperator::product;
    product.operands={std::move(clock),d};
    opposite.operation=DenseOperator::negate;
    opposite.operands={n};
    argument.operation=DenseOperator::sum;
    argument.operands={std::move(product),std::move(opposite)};
    return {{{},{},{},DenseFraction{std::move(n),d}},
            {{},{},{},DenseFraction{std::move(argument),std::move(d)}}};
}

struct HistoryPiece {
    Rational lower,upper;
    std::vector<Function> state,slope;
};

std::optional<Rational> at(Ring& ring,const Function& f,const Rational& time) {
    if(f.analyticNumerator) {
        const std::array box{point(time)};
        const auto range=f.range(IntervalArithmetic(ring.context,0),box);
        if(!range||range->lower!=range->upper)return {};
        return range->lower;
    }
    const auto denominator=atPoint(ring,f.denominator,time);
    if(denominator==0)return {};
    const Rational result=atPoint(ring,f.numerator,time)/denominator;
    checkCoefficient(result);
    return result;
}

std::string historyJetEquality(Ring& ring,const Function& left,const Function& right,const Rational& time) {
    if(!left.analyticNumerator&&!right.analyticNumerator)
        return at(ring,left,time)==at(ring,right,time)?"proved":"disproved";
    auto& c=ring.context;
    const Substitutions clock{{ring.ids.front(),c.rational(time.str())}};
    const auto term=[&](const Function& f,const Function& other) {
        const auto numerator=f.analyticNumerator?f.analyticNumerator:ring.expression(f.numerator);
        const auto denominator=other.analyticDenominator?other.analyticDenominator:ring.expression(other.denominator);
        return c.mul(c.substitute(numerator,clock),c.substitute(denominator,clock));
    };
    return c.zero(c.sub(term(left,right),term(right,left)));
}

bool nonzeroOn(Ring& ring,const Polynomial& polynomial,const Rational& lower,const Rational& upper) {
    if(atPoint(ring,polynomial,lower)==0||atPoint(ring,polynomial,upper)==0)return false;
    if(certified_delay_events::polynomialDegree(polynomial)==0)return true;
    const auto sequence=sturmSequence(ring,certified_delay_events::radical(ring,polynomial));
    return variations(ring,sequence,lower)==variations(ring,sequence,upper);
}

std::optional<Interval> historyRange(const IntervalArithmetic& arithmetic,const Function& expression,
                                     const Interval& window,unsigned depth=0) {
    const std::array box{window};
    if(const auto range=expression.range(arithmetic,box))return range;
    if(depth>=12||window.lower==window.upper)return {};
    const Rational midpoint=(window.lower+window.upper)/2;
    const auto left=historyRange(arithmetic,expression,{window.lower,midpoint},depth+1);
    if(!left)return {};
    const auto right=historyRange(arithmetic,expression,{midpoint,window.upper},depth+1);
    if(!right)return {};
    return hull(*left,*right);
}

using Box=std::vector<Interval>;

struct Slab {
    Rational begin,end;
    Box start,tube,slopes,arguments;
};

struct Past {
    Box states,slopes;
};

std::optional<Past> pastBox(const IntervalArithmetic& arithmetic,
                            const std::vector<HistoryPiece>& history,
                            const std::vector<Slab>& accepted,const Interval& argument) {
    Past past;
    const auto append=[&](std::size_t i,const Interval& state,const Interval& slope) {
        if(i==past.states.size()) {
            past.states.push_back(state);
            past.slopes.push_back(slope);
        } else {
            past.states[i]=hull(past.states[i],state);
            past.slopes[i]=hull(past.slopes[i],slope);
        }
    };
    const auto n=history.front().state.size();
    if(argument.lower<=0)for(const auto& piece:history) {
        if(piece.upper<argument.lower||piece.lower>argument.upper)continue;
        const Interval window{std::max(piece.lower,argument.lower),std::min(piece.upper,argument.upper)};
        for(std::size_t i=0;i<n;++i) {
            const auto state=historyRange(arithmetic,piece.state[i],window);
            const auto slope=historyRange(arithmetic,piece.slope[i],window);
            if(!state||!slope)return {};
            append(i,*state,*slope);
        }
    }
    if(argument.upper>0) {
        const auto first=std::lower_bound(accepted.begin(),accepted.end(),argument.lower,
            [](const auto& slab,const auto& time){return slab.end<time;});
        for(auto slab=first;slab!=accepted.end()&&slab->begin<=argument.upper;++slab) {
            const Interval offsets{
                std::max(slab->begin,argument.lower)-slab->begin,
                std::min(slab->end,argument.upper)-slab->begin};
            for(std::size_t i=0;i<n;++i) {
                const auto state=arithmetic.add(slab->start[i],arithmetic.multiply(offsets,slab->slopes[i]));
                append(i,state,slab->slopes[i]);
            }
        }
    }
    if(past.states.size()!=n)
        throw Error(4,"A certified delayed argument was not covered by the history and completed slabs.");
    return past;
}

struct Step {
    Slab slab;
    Box path;
    Box endpoint;
};

std::optional<Step> advance(const IntervalArithmetic& arithmetic,
                            const std::vector<Function>& field,const std::vector<Lag>& lag,
                            const std::vector<HistoryPiece>& history,
                            const std::vector<Slab>& accepted,const Box& start,
                            const Rational& historyLower,const Rational& begin,const Rational& end,
                            bool retarded) {
    const Rational duration=end-begin;
    Box tube;
    for(const auto& value:start)
        tube.push_back(arithmetic.enclose({value.lower-duration,value.upper+duration}));
    for(unsigned attempt=0;attempt<6;++attempt) {
        auto fieldInput=tube;
        fieldInput.push_back({begin,end});
        Box delayedStates,delayedSlopes;
        std::vector<Interval> arguments;
        for(std::size_t i=0;i<lag.size();++i) {
            const auto delay=lag[i].delay.range(arithmetic,fieldInput);
            if(!delay||delay->lower<=0)return {};
            // Exact point lags can attain the exact history endpoint.
            const auto q=delay->lower==delay->upper?
                std::optional<Interval>{Interval{begin-delay->lower,end-delay->upper}}:
                lag[i].argument.range(arithmetic,fieldInput);
            if(!q||q->lower<historyLower||q->upper>begin)return {};
            const auto past=pastBox(arithmetic,history,accepted,*q);
            if(!past)return {};
            delayedStates.insert(delayedStates.end(),past->states.begin(),past->states.end());
            delayedSlopes.insert(delayedSlopes.end(),past->slopes.begin(),past->slopes.end());
            arguments.push_back(*q);
        }
        fieldInput.insert(fieldInput.end(),delayedStates.begin(),delayedStates.end());
        if(!retarded)fieldInput.insert(fieldInput.end(),delayedSlopes.begin(),delayedSlopes.end());

        Box slopes,path,endpoint;
        auto expanded=tube;
        bool interior=true;
        for(std::size_t i=0;i<field.size();++i) {
            const auto slope=field[i].range(arithmetic,fieldInput);
            if(!slope)return {};
            const auto& derivative=*slope;
            const auto bound=arithmetic.add(start[i],arithmetic.multiply({0,duration},derivative));
            if(bound.lower<=tube[i].lower||bound.upper>=tube[i].upper) {
                interior=false;
                const Rational pad=(bound.upper-bound.lower+duration)/4;
                expanded[i]=arithmetic.enclose(hull(tube[i],{bound.lower-pad,bound.upper+pad}));
            }
            slopes.push_back(derivative);
            path.push_back(bound);
            endpoint.push_back(arithmetic.add(start[i],arithmetic.multiply(point(duration),derivative)));
        }
        if(interior)
            return Step{{begin,end,start,std::move(tube),std::move(slopes),std::move(arguments)},
                std::move(path),std::move(endpoint)};
        tube=std::move(expanded);
    }
    return {};
}

Json intervalRows(const Box& entries) {
    auto result=Json::array();
    for(const auto& entry:entries)
        result.push_back(Json::array({entry.lower.str(),entry.upper.str()}));
    return result;
}

std::vector<HistoryPiece> makeHistory(Ring& ring,const Json& entries,const Json& denominators,
                                      const std::vector<Rational>& edges,std::size_t n,bool analytic,
                                      bool retarded,std::string& reason) {
    if(!entries.is_array()||entries.size()!=n*(edges.size()-1)||
       !denominators.is_array()||(!denominators.empty()&&denominators.size()!=entries.size()))
        throw Error(1,"Supply one history coordinate per row and one polynomial piece per column.");
    const auto pieces=edges.size()-1;
    std::vector<HistoryPiece> result;
    for(std::size_t k=0;k<pieces;++k) {
        auto piece=HistoryPiece{edges[k],edges[k+1],{},{}};
        for(std::size_t i=0;i<n;++i) {
            const auto index=i*pieces+k;
            const auto top=ring.graph(entries.at(index));
            const auto bottom=ring.graph(denominators.empty()?Json("1"):denominators.at(index));
            const bool analyticDenominator=analytic&&hasElementary(bottom);
            const auto den=analyticDenominator?ring.zero():ring.fromGraph(bottom);
            if(!analyticDenominator&&!nonzeroOn(ring,den,piece.lower,piece.upper)) {
                reason="history_pole";
                return {};
            }
            Function state,slope;
            if(analytic&&(hasElementary(top)||analyticDenominator)) {
                auto& c=ring.context;
                const auto numerator=fromExpressionGraph(c,top);
                const auto denominator=fromExpressionGraph(c,bottom);
                const auto differentiated=c.sub(c.mul(c.diff(numerator,ring.ids.front()),denominator),
                                                c.mul(numerator,c.diff(denominator,ring.ids.front())));
                const auto function=[&](const Expr& up,const Expr& down) {
                    auto numeratorTree=denseExpression(c,expressionGraph(c,up),ring.ids,true);
                    auto denominatorTree=denseExpression(c,expressionGraph(c,down),ring.ids,true);
                    return Function{{},{},{0},DenseFraction{std::move(numeratorTree),std::move(denominatorTree)},up,down};
                };
                state=function(numerator,denominator);
                slope=function(differentiated,c.pow(denominator,2));
                if(analyticDenominator&&!historyRange(IntervalArithmetic(c,64),state,{piece.lower,piece.upper})) {
                    reason="history_analytic_denominator_not_separated";
                    return {};
                }
            } else {
                auto num=ring.fromGraph(top);
                auto numerator=ring.multiply(ring.derivative(num,0),den);
                ring.addScaled(numerator,ring.multiply(num,ring.derivative(den,0)),{},-1);
                state=Function{std::move(num),den,{0}};
                slope=Function{std::move(numerator),ring.multiply(den,den),{0}};
            }
            if(k>0) {
                const auto valueIdentity=historyJetEquality(ring,state,result.back().state[i],piece.lower);
                if(valueIdentity!="proved") {
                    reason=valueIdentity=="disproved"?"history_piece_value_mismatch":
                        "history_piece_value_identity_unresolved";
                    return {};
                }
                if(!retarded) {
                    const auto slopeIdentity=historyJetEquality(ring,slope,result.back().slope[i],piece.lower);
                    if(slopeIdentity!="proved") {
                        reason=slopeIdentity=="disproved"?"history_piece_derivative_mismatch":
                            "history_piece_derivative_identity_unresolved";
                        return {};
                    }
                }
            }
            piece.state.push_back(std::move(state));
            piece.slope.push_back(std::move(slope));
        }
        result.push_back(std::move(piece));
    }
    return result;
}

const HistoryPiece& historyAt(const std::vector<HistoryPiece>& history,const Rational& time) {
    const auto piece=std::lower_bound(history.begin(),history.end(),time,
        [](const HistoryPiece& data,const Rational& t){return data.upper<t;});
    if(piece==history.end()||time<piece->lower)
        throw Error(4,"An exact initial delayed argument fell outside the certified history.");
    return *piece;
}

std::optional<Box> compatibleInitialState(ScalarContext& context,Ring& timeRing,
                            const std::vector<Function>& field,const std::vector<Lag>& lag,
                            const std::vector<HistoryPiece>& history,
                            const Rational& historyLower,std::string& reason) {
    const IntervalArithmetic exact(context,0);
    Box initial;
    for(const auto& coordinate:history.back().state) {
        const auto value=at(timeRing,coordinate,0);
        if(!value) {reason="initial_history_value_not_exact";return {};}
        initial.push_back(point(*value));
    }
    auto input=initial;
    input.push_back(point(0));
    Box states,slopes;
    for(const auto& entry:lag) {
        const auto delay=entry.delay.range(exact,input);
        if(!delay) {
            reason="initial_lag_pole";
            return {};
        }
        if(delay->lower!=delay->upper) {reason="initial_lag_not_exact";return {};}
        if(delay->lower<=0) {
            reason="initial_lag_nonpositive";
            return {};
        }
        const Rational time=-delay->lower;
        if(time<historyLower) {
            reason="initial_history_domain_failed";
            return {};
        }
        const auto& piece=historyAt(history,time);
        for(std::size_t i=0;i<initial.size();++i) {
            const auto value=at(timeRing,piece.state[i],time);
            const auto slope=at(timeRing,piece.slope[i],time);
            if(!value||!slope) {reason="initial_delayed_history_not_exact";return {};}
            states.push_back(point(*value));
            slopes.push_back(point(*slope));
        }
    }
    input.insert(input.end(),states.begin(),states.end());
    input.insert(input.end(),slopes.begin(),slopes.end());
    for(std::size_t i=0;i<field.size();++i) {
        const auto derivative=field[i].range(exact,input);
        if(!derivative) {
            reason="initial_field_pole";
            return {};
        }
        const auto slope=at(timeRing,history.back().slope[i],0);
        if(!slope||derivative->lower!=derivative->upper) {
            reason="initial_derivative_identity_unresolved";
            return {};
        }
        if(derivative->lower!=*slope) {
            reason="history_derivative_mismatch";
            return {};
        }
    }
    return initial;
}

// Match nonrational startup jets by exact symbolic identities. Directed
// enclosures locate the initial state and separate the RHS denominators.
std::optional<Box> analyticInitialState(Ring& timeRing,const Json& request,
                            const std::vector<std::string>& symbols,std::size_t n,
                            const std::vector<HistoryPiece>& history,const Rational& historyLower) {
    auto& context=timeRing.context;
    const IntervalArithmetic arithmetic(context,64);
    const auto exactAt=[&](const Function& value,const Rational& time) {
        const auto numerator=value.analyticNumerator?value.analyticNumerator:timeRing.expression(value.numerator);
        const auto denominator=value.analyticDenominator?value.analyticDenominator:timeRing.expression(value.denominator);
        const Substitutions point{{timeRing.ids.front(),context.rational(time.str())}};
        return context.div(context.substitute(numerator,point),context.substitute(denominator,point));
    };
    const auto read=[&](const Json& entry,const Substitutions& substitutions) {
        return context.simplify(context.substitute(context.parse(entry.get_ref<const std::string&>()),substitutions));
    };
    const auto rational=[&](const Expr& expression)->std::optional<Rational> {
        const auto graph=expressionGraph(context,expression);
        if(graph.at("kind")!="rational")return {};
        return denseRational(graph);
    };
    Box initial;
    Substitutions substitutions{{symbols[n],context.integer(0)}};
    for(std::size_t i=0;i<n;++i) {
        const auto& entry=history.back().state[i];
        const auto enclosure=historyRange(arithmetic,entry,point(0));
        if(!enclosure)return {};
        initial.push_back(*enclosure);
        substitutions[symbols[i]]=exactAt(entry,0);
    }
    const auto& lag=request.at("lag");
    const auto lagDen=request.value("lag_denominator",Json::array());
    const auto derivativeOffset=n+1+lag.size()*n;
    for(std::size_t i=0;i<lag.size();++i) {
        const auto numerator=rational(read(lag[i],substitutions));
        const auto denominator=lagDen.empty()?std::optional<Rational>(1):rational(read(lagDen[i],substitutions));
        if(!numerator||!denominator||*denominator==0)return {};
        const Rational delay=*numerator/(*denominator);
        if(delay<=0||-delay<historyLower)return {};
        const Rational delayedTime=-delay;
        const auto& piece=historyAt(history,delayedTime);
        for(std::size_t j=0;j<n;++j) {
            substitutions[symbols[n+1+i*n+j]]=exactAt(piece.state[j],delayedTime);
            substitutions[symbols[derivativeOffset+i*n+j]]=exactAt(piece.slope[j],delayedTime);
        }
    }
    const auto& rhs=request.at("entries");
    const auto fieldDen=request.value("rhs_denominator",Json::array());
    const std::array box{point(0)};
    const std::vector<std::string> noSymbols;
    for(std::size_t i=0;i<n;++i) {
        const auto numerator=read(rhs[i],substitutions);
        const auto denominator=fieldDen.empty()?context.integer(1):read(fieldDen[i],substitutions);
        const auto den=denseExpression(context,expressionGraph(context,denominator),noSymbols,true).range(arithmetic,box);
        if(den.lower<=0&&den.upper>=0)return {};
        const auto slope=exactAt(history.back().slope[i],0);
        if(context.zero(context.sub(numerator,context.mul(denominator,slope)))!="proved")return {};
    }
    // The only generated conditions come from history denominators. Those
    // were already separated on the full closed history pieces.
    if(context.approximate())return {};
    return initial;
}

std::optional<Box> retardedInitialState(Ring& ring,const std::vector<HistoryPiece>& history) {
    Box initial;
    const IntervalArithmetic arithmetic(ring.context,64);
    for(const auto& coordinate:history.back().state) {
        if(const auto exact=at(ring,coordinate,0))initial.push_back(point(*exact));
        else if(const auto bound=historyRange(arithmetic,coordinate,point(0)))initial.push_back(*bound);
        else return {};
    }
    return initial;
}

#include "symbolic_neutral_delay_grazing.inc"

struct Event {
    Function value;
    std::vector<Function> gradient;
    std::vector<EventFactor> grazing;
    Json reduction=nullptr;
};

std::vector<Event> makeEvents(Ring& parser,const Json& entries,const std::vector<std::string>& coordinates,
                              bool analytic) {
    if(!entries.is_array()||entries.size()>8)
        throw Error(1,"Supply at most eight neutral-delay event expressions.");
    auto& context=parser.context;
    std::vector<Event> result;
    for(const auto& entry:entries) {
        const auto expression=context.parse(entry.get_ref<const std::string&>());
        result.push_back({makeFunction(parser,entry,Json("1"),coordinates,analytic),
            eventGradient(parser,expression,coordinates,analytic),{},nullptr});
    }
    return result;
}

std::optional<Interval> eventRange(const Function& function,const IntervalArithmetic& arithmetic,
                                   Box state,const Interval& time) {
    state.push_back(time);
    return function.range(arithmetic,state);
}

int eventSign(const std::optional<Interval>& bounds) {
    if(!bounds)return 0;
    return bounds->lower>0?1:bounds->upper<0?-1:0;
}

Box eventStateBounds(const IntervalArithmetic& arithmetic,const Slab& slab,const Box& end,
                     const Interval& time) {
    const Interval elapsed{time.lower-slab.begin,time.upper-slab.begin};
    const Interval untilEnd{time.lower-slab.end,time.upper-slab.end};
    Box state;
    for(std::size_t i=0;i<slab.start.size();++i) {
        const auto forward=arithmetic.add(slab.start[i],arithmetic.multiply(elapsed,slab.slopes[i]));
        const auto backward=arithmetic.add(end[i],arithmetic.multiply(untilEnd,slab.slopes[i]));
        const auto low=std::max({slab.tube[i].lower,forward.lower,backward.lower});
        const auto high=std::min({slab.tube[i].upper,forward.upper,backward.upper});
        if(low>high)throw Error(4,"A validated state has inconsistent event-window bounds.");
        state.push_back({low,high});
    }
    return state;
}

struct EventJetSide {
    unsigned order;
    Interval support,derivative;
    int sign;
};

struct EventJetSides {
    std::optional<EventJetSide> left,right;
};

struct EventLedger {
    Json candidates=Json::array();
    std::set<std::pair<std::size_t,Rational>> exactGrazings;
    std::map<std::pair<std::size_t,Rational>,EventJetSides> jetSides;
    std::size_t count=0,excluded=0,crossings=0,grazings=0,jetContacts=0,oneSidedContacts=0,unresolved=0,brackets=0;

    void record(Json witness) {
        if(candidates.size()<512)candidates.push_back(std::move(witness));
        ++brackets;
    }
};

enum class EventWindow { excluded, isolated, unresolved };

std::optional<Interval> eventDerivative(const std::vector<Function>& gradient,
    const IntervalArithmetic& arithmetic,const Slab& slab,Box input,const Interval& time) {
    input.push_back(time);
    auto derivative=gradient.back().range(arithmetic,input);
    for(std::size_t axis=0;axis<slab.slopes.size()&&derivative;++axis) {
        const auto partial=gradient[axis].range(arithmetic,input);
        if(!partial)return {};
        derivative=arithmetic.add(*derivative,arithmetic.multiply(*partial,slab.slopes[axis]));
    }
    return derivative;
}

#include "symbolic_delay_contact_jets.inc"

bool recordEventJet(EventJet& jets,const Box& state,const Box& start,const Box& end,const Interval& time,
                    std::size_t index,EventLedger& ledger) {
    for(const bool atLeft:{true,false}) {
        const auto& contact=atLeft?time.lower:time.upper;
        const auto proof=jets.certify(state,atLeft?start:end,time,contact);
        if(!proof)continue;
        const auto key=std::pair{index,contact};
        if(ledger.exactGrazings.contains(key))return true;
        auto& sides=ledger.jetSides[key];
        const int derivativeSign=proof->derivative.lower>0?1:-1;
        const int sideSign=(!atLeft&&proof->order%2!=0)?-derivativeSign:derivativeSign;
        auto& side=atLeft?sides.right:sides.left;
        side=EventJetSide{proof->order,time,proof->derivative,sideSign};
        return true;
    }
    return false;
}

void completeEventJets(EventLedger& ledger) {
    const auto sideEvidence=[](const EventJetSide& side) {
        return Json{{"order",side.order},{"support_window",{side.support.lower.str(),side.support.upper.str()}},
            {"first_nonzero_derivative",intervalRows({side.derivative}).front()},{"event_sign",side.sign}};
    };
    for(const auto& [key,sides]:ledger.jetSides) {
        if(ledger.exactGrazings.contains(key))continue;
        const auto& [index,contact]=key;
        auto witness=Json{{"event",index},{"lower",contact.str()},{"upper",contact.str()},
            {"method","exact_point_jet_and_strict_lie_derivative"}};
        if(sides.left)witness["left"]=sideEvidence(*sides.left);
        if(sides.right)witness["right"]=sideEvidence(*sides.right);
        if(sides.left&&sides.right) {
            if(sides.left->order==sides.right->order)witness["multiplicity"]=sides.left->order;
            if(sides.left->sign==sides.right->sign) {
                witness["classification"]="unique_grazing_contact";
                witness["touch_side"]=sides.right->sign;
                ++ledger.grazings;
            } else {
                witness["classification"]="unique_degenerate_crossing";
                witness["direction"]=sides.right->sign;
                ++ledger.crossings;
            }
        } else {
            // A history knot can change the derivative order or the sign at a
            // contact. One-sided evidence is never a two-sided crossing or touch.
            witness["classification"]="unique_one_sided_degenerate_contact";
            ++ledger.oneSidedContacts;
        }
        ++ledger.jetContacts;
        ledger.record(std::move(witness));
    }
}

bool recordGrazing(const IntervalArithmetic& arithmetic,const Event& event,const Slab& slab,
                   const Box& state,const Box& start,const Box& end,const Interval& time,
                   std::size_t index,EventLedger& ledger) {
    for(const auto& factor:event.grazing) {
        const auto cofactor=eventRange(factor.cofactor,arithmetic,state,time);
        const auto side=eventSign(cofactor);
        if(side==0)continue;
        const auto left=eventRange(factor.base,arithmetic,start,point(time.lower));
        const auto right=eventRange(factor.base,arithmetic,end,point(time.upper));
        const auto exactlyZero=[](const std::optional<Interval>& bounds) {
            return bounds&&bounds->lower==0&&bounds->upper==0;
        };
        const bool atLeft=exactlyZero(left),atRight=exactlyZero(right);
        const auto from=eventSign(left),to=eventSign(right);
        if(from*to!=-1&&!atLeft&&!atRight)continue;
        const auto derivative=eventDerivative(factor.gradient,arithmetic,slab,state,time);
        const auto orientation=eventSign(derivative);
        if(orientation==0||(!atLeft&&from!=-orientation)||(!atRight&&to!=orientation)||
           (atLeft&&atRight))continue;
        if(atLeft||atRight) {
            const auto& endpoint=atLeft?time.lower:time.upper;
            if(!ledger.exactGrazings.emplace(index,endpoint).second)return true;
        }
        auto witness=Json{{"event",index},
            {"lower",(atRight?time.upper:time.lower).str()},{"upper",(atLeft?time.lower:time.upper).str()},
            {"classification","unique_grazing_contact"},{"multiplicity",factor.multiplicity},
            {"touch_side",side},{"factor",factor.baseSource},{"cofactor",factor.cofactorSource},
            {"factor_left_value",intervalRows({*left}).front()},
            {"factor_right_value",intervalRows({*right}).front()},
            {"factor_derivative",intervalRows({*derivative}).front()},
            {"cofactor_bounds",intervalRows({*cofactor}).front()}};
        if(atLeft||atRight)witness["one_sided_support_window"]={time.lower.str(),time.upper.str()};
        if(!event.reduction.is_null())witness["invariant_reduction"]=event.reduction;
        ledger.record(std::move(witness));
        ++ledger.grazings;
        return true;
    }
    return false;
}

EventWindow classifyEventWindow(const IntervalArithmetic& arithmetic,const Event& event,
                                const Slab& slab,const Box& end,const Interval& time,
                                std::size_t index,unsigned depth,EventLedger& ledger,EventJet* jets) {
    const auto state=eventStateBounds(arithmetic,slab,end,time);
    if(eventSign(eventRange(event.value,arithmetic,state,time))!=0)return EventWindow::excluded;
    const auto startState=eventStateBounds(arithmetic,slab,end,point(time.lower));
    const auto endState=eventStateBounds(arithmetic,slab,end,point(time.upper));
    const auto left=eventRange(event.value,arithmetic,startState,point(time.lower));
    const auto right=eventRange(event.value,arithmetic,endState,point(time.upper));
    const auto derivative=eventDerivative(event.gradient,arithmetic,slab,state,time);
    const auto from=eventSign(left),to=eventSign(right),direction=eventSign(derivative);
    if(from!=0&&from==to&&derivative&&(derivative->lower>=0||derivative->upper<=0))
        return EventWindow::excluded;
    if(direction!=0&&from==-direction&&to==direction) {
        ledger.record({{"event",index},{"lower",time.lower.str()},{"upper",time.upper.str()},
            {"classification","unique_transverse_crossing"},{"direction",direction},
            {"left_value",intervalRows({*left}).front()},{"right_value",intervalRows({*right}).front()},
            {"derivative",intervalRows({*derivative}).front()}});
        ++ledger.crossings;
        return EventWindow::isolated;
    }
    if(recordGrazing(arithmetic,event,slab,state,startState,endState,time,index,ledger)||
       (jets&&recordEventJet(*jets,state,startState,endState,time,index,ledger)))
        return EventWindow::isolated;
    if(depth>0) {
        const Rational middle=(time.lower+time.upper)/2;
        const auto first=classifyEventWindow(arithmetic,event,slab,end,{time.lower,middle},index,depth-1,ledger,jets);
        const auto second=classifyEventWindow(arithmetic,event,slab,end,{middle,time.upper},index,depth-1,ledger,jets);
        if(first==EventWindow::unresolved||second==EventWindow::unresolved)return EventWindow::unresolved;
        if(first==EventWindow::isolated||second==EventWindow::isolated)return EventWindow::isolated;
        return EventWindow::excluded;
    }
    ledger.record({{"event",index},{"lower",time.lower.str()},{"upper",time.upper.str()},
        {"classification","unresolved"}});
    return EventWindow::unresolved;
}

void certifyEvents(Ring& clockRing,Json& report,const IntervalArithmetic& arithmetic,
                   const std::vector<Event>& events,const std::vector<Slab>& slabs,
                   const Box& finalState,bool trajectoryComplete,unsigned subdivisions,
                   const Json& request,const std::vector<std::string>& present,
                   const std::vector<HistoryPiece>& history,unsigned jetOrder,
                   const std::vector<Rational>& contactTimes) {
    auto& context=clockRing.context;
    EventLedger ledger;
    bool resourceLimited=false;
    for(std::size_t i=0;i<slabs.size()&&!resourceLimited;++i) {
        const auto& slab=slabs[i];
        const auto& end=i+1<slabs.size()?slabs[i+1].start:finalState;
        for(std::size_t j=0;j<events.size();++j) {
            try {
                context.tick();
                std::unique_ptr<EventJet> jets;
                if(jetOrder&&eventSign(eventRange(events[j].value,arithmetic,slab.tube,{slab.begin,slab.end}))==0) {
                    try {
                        jets=std::make_unique<EventJet>(clockRing,request,present,history,slab,
                            request.at("events").at(j),jetOrder);
                    } catch(const Error& failure) {
                        if(failure.status!=1&&failure.status!=2)throw;
                    }
                }
                std::vector<Rational> edges{slab.begin};
                for(const auto& contact:contactTimes)
                    if(contact>slab.begin&&contact<slab.end)edges.push_back(contact);
                edges.push_back(slab.end);
                bool excluded=true,unresolved=false;
                for(std::size_t at=1;at<edges.size();++at) {
                    const auto classification=classifyEventWindow(arithmetic,events[j],slab,end,
                        {edges[at-1],edges[at]},j+1,subdivisions,ledger,jets.get());
                    excluded=excluded&&classification==EventWindow::excluded;
                    unresolved=unresolved||classification==EventWindow::unresolved;
                }
                ++ledger.count;
                if(excluded)++ledger.excluded;
                if(unresolved)++ledger.unresolved;
            } catch(const Error& failure) {
                if(failure.status!=7)throw;
                resourceLimited=true;
                break;
            }
        }
    }
    completeEventJets(ledger);
    const auto unresolved=ledger.unresolved+events.size()*slabs.size()-ledger.count;
    report["event_count"]=events.size();
    report["event_crossing_count"]=ledger.crossings;
    report["event_grazing_count"]=ledger.grazings;
    report["event_jet_count"]=ledger.jetContacts;
    report["event_one_sided_count"]=ledger.oneSidedContacts;
    report["event_excluded_pairs"]=ledger.excluded;
    report["event_unresolved_pairs"]=unresolved;
    report["event_coverage_complete"]=static_cast<int>(trajectoryComplete&&unresolved==0);
    report["event_processed_pairs"]=ledger.count;
    report["event_report_truncated"]=static_cast<int>(ledger.brackets>ledger.candidates.size()||resourceLimited);
    report["event_brackets"]=std::move(ledger.candidates);
}

Json certify(ScalarContext& context,const Json& request,bool retarded=false) {
    auto now=request.at("variables").get<std::vector<std::string>>();
    const auto delayed=request.at("delayed").get<std::vector<std::string>>();
    if(retarded&&request.contains("delayed_derivatives"))
        throw Error(1,"Retarded delay bounds do not take delayed derivative symbols.");
    const auto slopes=retarded?std::vector<std::string>{}:request.at("delayed_derivatives").get<std::vector<std::string>>();
    const auto clock=request.at("time").get<std::string>();
    const auto bits=request.value("bits",40u);
    const auto maxSteps=request.value("max_steps",128u);
    const auto halvings=request.value("max_halvings",8u);
    const auto eventBisections=request.value("event_bisections",3u);
    if(eventBisections>8)throw Error(1,"Delay event subdivision depth must be in 0..8.");
    const auto jetOrder=request.value("event_jet_order",0u);
    if(jetOrder==1||jetOrder>6)throw Error(1,"Use event_jet_order=0 or an order from 2 to 6.");
    const auto& rhs=request.at("entries");
    const auto& historyEntries=request.at("history");
    const auto& lagEntries=request.at("lag");
    const auto fieldDen=request.value("rhs_denominator",Json::array());
    const auto lagDen=request.value("lag_denominator",Json::array());
    const auto historyDen=request.value("history_denominator",Json::array());
    const auto knots=request.value("history_knots",Json::array());
    const bool analytic=request.value("analytic",false);
    const auto n=now.size();
#ifndef PENTA_HAVE_FLINT
    if(analytic||jetOrder)throw Error(4,"Analytic delay bounds and contact jets require the optional FLINT Arb module.");
#endif
    if(context.complex()||context.approximate()||!context.conditions().empty()||
       n==0||n>16||!rhs.is_array()||rhs.size()!=n||!historyEntries.is_array()||
       !lagEntries.is_array()||lagEntries.empty()||lagEntries.size()>12||
       delayed.size()!=n*lagEntries.size()||(!retarded&&slopes.size()!=delayed.size())||
       !fieldDen.is_array()||(!fieldDen.empty()&&fieldDen.size()!=n)||
       !lagDen.is_array()||(!lagDen.empty()&&lagDen.size()!=lagEntries.size())||
       !knots.is_array()||knots.size()>31||
       bits<16||bits>80||maxSteps<1||maxSteps>256||halvings>10)
        throw Error(1,"Use 1 to 16 states and 1 to 12 lags with matching blocks, at most 32 history pieces, 16 to 80 bits, up to 256 steps and up to ten halvings.");
    now.push_back(clock);
    auto symbols=now;
    symbols.insert(symbols.end(),delayed.begin(),delayed.end());
    symbols.insert(symbols.end(),slopes.begin(),slopes.end());
    if(std::set<std::string>(symbols.begin(),symbols.end()).size()!=symbols.size())
        throw Error(1,"Present, clock, delayed state and delayed derivative symbols must be distinct.");
    Ring timeRing(context,{{"variables",{clock}}});
    const auto historyLower=certified_delay_events::exactConstant(timeRing,request.at("history_lower"));
    const auto upper=certified_delay_events::exactConstant(timeRing,request.at("upper"));
    const auto step=certified_delay_events::exactConstant(timeRing,request.at("step"));
    if(historyLower>=0||upper<=0||step<=0)
        throw Error(1,"Use a negative history start, positive final time and positive maximum step.");
    std::vector<Rational> edges{historyLower};
    for(const auto& entry:knots) {
        const auto knot=certified_delay_events::exactConstant(timeRing,entry);
        if(knot<=edges.back()||knot>=0)
            throw Error(1,"History knots must increase strictly between history_lower and zero.");
        edges.push_back(knot);
    }
    edges.push_back(0);
    const auto pieces=edges.size()-1;
    if(request.value("history_columns",pieces)!=pieces||request.value("history_denominator_columns",pieces)!=pieces)
        throw Error(1,"Use one history column for each interval defined by history_knots.");

    std::vector<Function> field;
    std::vector<Lag> lags;
    for(std::size_t i=0;i<n;++i)
        field.push_back(makeFunction(timeRing,rhs[i],fieldDen.empty()?Json("1"):fieldDen[i],symbols,analytic));
    for(std::size_t i=0;i<lagEntries.size();++i)
        lags.push_back(makeLag(timeRing,lagEntries[i],lagDen.empty()?Json("1"):lagDen[i],now,analytic));

    const auto eventExpressions=request.value("events",Json::array());
    auto events=makeEvents(timeRing,eventExpressions,now,analytic);
    const auto contactInput=request.value("event_contact_times",Json::array());
    if(!contactInput.is_array()||contactInput.size()>8||
       ((!contactInput.empty()||jetOrder)&&(events.empty()||!jetOrder)))
        throw Error(1,"Contact times require an event column and event_jet_order. Supply at most eight times.");
    std::vector<Rational> contactTimes;
    for(const auto& input:contactInput) {
        const auto time=certified_delay_events::exactConstant(timeRing,input);
        if(time<0||time>upper)throw Error(1,"Each contact time must lie in the requested trajectory interval.");
        contactTimes.push_back(time);
    }
    std::sort(contactTimes.begin(),contactTimes.end());
    if(std::adjacent_find(contactTimes.begin(),contactTimes.end())!=contactTimes.end())
        throw Error(1,"Contact times must be distinct.");
    const bool grazing=request.value("event_grazing",false);
    if(request.contains("event_invariants")&&(!grazing||events.empty()))
        throw Error(1,"Event invariants require event_grazing and an event column.");
    const auto* prefix=retarded?"verified_prefix_of_retarded_solution":"verified_prefix_of_classical_neutral_solution";
    auto report=status("unresolved",prefix);
    report["scope"]=retarded?(analytic?"analytic retarded DDE with continuous piecewise history":
        "exact rational retarded DDE with continuous piecewise rational history"):
        analytic?"C1 analytic neutral DDE with exact startup jets and positive retarded lags":
        "exact rational neutral DDE with piecewise C1 rational history and positive retarded lags";
    report["analytic"]=static_cast<int>(analytic);
    report["lag_count"]=lags.size();
    report["state_count"]=n;
    report["history_piece_count"]=edges.size()-1;
    report["dense_expression_count"]=std::ranges::count_if(field,[](const auto& f){return f.dense.has_value();})+
        std::ranges::count_if(lags,[](const auto& lag){return lag.delay.dense.has_value();});
    report["trajectory_complete"]=0;
    report["slab_count"]=0;
    report["proved_until"]="0";
    report["failed_attempts"]=0;
    report["execution"]="partial";
    std::string reason;
    const auto history=makeHistory(timeRing,historyEntries,historyDen,edges,n,analytic,retarded,reason);
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"Use unconditional exact rational polynomial numerators and explicit polynomial denominators.");
    auto initial=history.empty()?std::optional<Box>{}:retarded?retardedInitialState(timeRing,history):
        compatibleInitialState(context,timeRing,field,lags,history,historyLower,reason);
    if(retarded&&!initial&&reason.empty())reason="initial_history_value_unresolved";
    bool symbolicStartup=false;
    if(!retarded&&!initial&&analytic&&!history.empty()&&
       (reason=="initial_history_value_not_exact"||reason=="initial_lag_not_exact"||
        reason=="initial_delayed_history_not_exact"||reason=="initial_derivative_identity_unresolved")) {
        initial=analyticInitialState(timeRing,request,symbols,n,history,historyLower);
        context.clearConditions();
        symbolicStartup=initial.has_value();
    }
    report["symbolic_startup"]=static_cast<int>(symbolicStartup);
    if(!initial) {
        if(analytic&&reason=="initial_field_pole")reason="initial_field_denominator_not_separated";
        if(analytic&&reason=="initial_lag_pole")reason="initial_lag_denominator_not_separated";
        report["verification"]=reason;
        report["diagnostic"]=retarded?"Check the history piece domains and continuity at their junctions.":
            "Check the history piece domains and junctions, and the initial lag and derivative identities.";
        return report;
    }

    Rational current=0;
    report["initial_bounds"]=intervalRows(*initial);
    auto endpoint=std::move(*initial);
    std::vector<Slab> accepted;
    auto ledger=Json::array(),output=Json::array();
    unsigned failed=0,postZero=0;
    const std::size_t columns=2+4*n;
    const IntervalArithmetic arithmetic(context,bits);
    for(unsigned i=0;i<maxSteps&&current<upper;++i) {
        Rational duration=std::min(step,Rational(upper-current));
        std::optional<Step> found;
        try {
            for(unsigned level=0;level<=halvings;++level) {
                context.tick();
                found=advance(arithmetic,field,lags,history,accepted,endpoint,
                    historyLower,current,current+duration,retarded);
                if(found)break;
                ++failed;
                duration/=2;
            }
        } catch(const Error& failure) {
            if(failure.status!=7)throw;
            reason="resource_limit";
            report["diagnostic"]=failure.what();
            break;
        }
        if(!found) {
            reason="tube_inclusion_unresolved";
            break;
        }
        endpoint=std::move(found->endpoint);
        auto& slab=found->slab;
        if(output.size()+columns<=4096) {
            output.push_back(slab.begin.str());
            output.push_back(slab.end.str());
            for(std::size_t j=0;j<n;++j) {
                const auto& path=found->path[j];
                output.push_back(path.lower.str());
                output.push_back(path.upper.str());
                output.push_back(slab.slopes[j].lower.str());
                output.push_back(slab.slopes[j].upper.str());
            }
        }
        if(std::ranges::any_of(slab.arguments,[](const auto& arg){return arg.upper>0;}))++postZero;
        ledger.push_back({{"begin",slab.begin.str()},{"end",slab.end.str()},
            {"start",intervalRows(slab.start)},{"a_priori_box",intervalRows(slab.tube)},
            {"slopes",intervalRows(slab.slopes)},
            {"delayed_arguments",intervalRows(slab.arguments)},{"endpoint",intervalRows(endpoint)}});
        current=slab.end;
        accepted.push_back(std::move(slab));
    }
    const bool complete=current==upper;
    report["execution"]=complete?"completed":"partial";
    report["verification"]=complete?(analytic?"outward_analytic_method_of_steps_verified":"outward_rational_method_of_steps_verified"):
        reason.empty()?"step_limit_reached":reason;
    report["coverage"]=complete?"complete_for_declared_time_interval":prefix;
    report["evidence"]=retarded?(analytic?"continuous_history_and_arb_causal_interval_inclusion":
        "continuous_history_and_exact_causal_interval_inclusion"):
        analytic?"exact_c1_startup_and_arb_causal_interval_inclusion":
        "c1_history_exact_causal_interval_inclusion_and_outward_integral_bounds";
    report["trajectory_complete"]=static_cast<int>(complete);
    report["slab_count"]=accepted.size();
    report["proved_until"]=current.str();
    report["failed_attempts"]=failed;
    report["text"]=std::to_string(accepted.size())+(retarded?" rigorous retarded delay slabs through time ":
        " rigorous neutral delay slabs through time ")+current.str()+".";
    report["post_zero_slabs"]=postZero;
    report["value_truncated"]=static_cast<int>(output.size()/columns<accepted.size());
    report["rows"]=output.size()/columns;
    report["columns"]=columns;
    report["entries"]=std::move(output);
    report["endpoint_bounds"]=intervalRows(endpoint);
    report["slabs"]=std::move(ledger);
    if(grazing) {
        report["event_invariants_verified"]=0;
        try {
            Json invariantProof=nullptr;
            auto invariants=verifyEventInvariants(timeRing,request,now,history.back(),invariantProof);
            report["event_invariants_verified"]=invariants?invariants->equations.size():0;
            report["event_invariant_proof"]=std::move(invariantProof);
            for(std::size_t i=0;i<events.size();++i) {
                const auto original=context.parse(eventExpressions[i].get_ref<const std::string&>());
                const auto expression=invariants?reduceEventByInvariants(*invariants,original,events[i].reduction):original;
                events[i].grazing=prepareEventFactors(timeRing,expression,now,analytic);
            }
        } catch(const Error& failure) {
            if(failure.status!=7)throw;
            report["event_grazing_setup_diagnostic"]=failure.what();
        }
    }
    if(!events.empty())certifyEvents(timeRing,report,arithmetic,events,accepted,endpoint,complete,eventBisections,
        request,now,history,jetOrder,contactTimes);
    return report;
}

} // namespace neutral_delay_bounds
