// An exact zero jet proves contact existence. A strict enclosure of the
// first nonzero Lie derivative establishes multiplicity and uniqueness by Taylor's theorem.
// A smooth history piece is substituted only when the entire delayed argument stays in it.
class EventJet {
public:
    EventJet(Ring& parser,const Json& request,const std::vector<std::string>& present,
             const std::vector<HistoryPiece>& history,const Slab& slab,const Json& expression,
             unsigned order)
        : local_(false,[&driver=parser.context](std::size_t units){driver.tick(units);}), present_(present) {
        auto read=[&](const Json& input) {return local_.parse(input.get_ref<const std::string&>());};
        auto field=std::vector<Expr>(present.size()-1);
        const auto delayed=request.at("delayed").get<std::vector<std::string>>();
        const auto slopes=request.value("delayed_derivatives",std::vector<std::string>{});
        const auto den=request.value("rhs_denominator",Json::array());
        const auto lagDen=request.value("lag_denominator",Json::array());
        const auto& clock=present.back();
        const auto& rhs=request.at("entries");
        std::vector<Expr> lagArgument(slab.arguments.size());
        const auto prepareField=[&](std::size_t axis)->Expr {
            if(field[axis])return field[axis];
            auto numerator=read(rhs[axis]);
            auto denominator=den.empty()?local_.integer(1):read(den[axis]);
            auto used=local_.symbols(numerator);
            const auto usedBelow=local_.symbols(denominator);
            used.insert(usedBelow.begin(),usedBelow.end());
            Substitutions bindings;
            const auto bind=[&](const std::vector<std::string>& symbols,bool derivative) {
                for(std::size_t index=0;index<symbols.size();++index) {
                    if(!used.contains(symbols[index]))continue;
                    const auto lag=index/field.size(),coordinate=index%field.size();
                    const auto& argument=slab.arguments[lag];
                    const auto piece=std::ranges::find_if(history,[&](const auto& value) {
                        return value.lower<=argument.lower&&value.upper>=argument.upper;
                    });
                    if(piece==history.end())return false;
                    if(!lagArgument[lag]) {
                        const auto lagNum=read(request.at("lag").at(lag));
                        const auto lagDivisor=lagDen.empty()?local_.integer(1):read(lagDen[lag]);
                        lagArgument[lag]=local_.sub(local_.variable(clock),local_.div(lagNum,lagDivisor));
                    }
                    const auto& historyValue=derivative?piece->slope[coordinate]:piece->state[coordinate];
                    const auto historyTop=historyValue.analyticNumerator?parser.context.source(historyValue.analyticNumerator):
                        parser.source(historyValue.numerator);
                    const auto historyBottom=historyValue.analyticDenominator?parser.context.source(historyValue.analyticDenominator):
                        parser.source(historyValue.denominator);
                    const Substitutions shifted{{clock,lagArgument[lag]}};
                    const auto h=local_.substitute(local_.parse(historyTop),shifted);
                    const auto d=local_.substitute(local_.parse(historyBottom),shifted);
                    bindings.emplace(symbols[index],local_.div(h,d));
                }
                return true;
            };
            if(!bind(delayed,false)||!bind(slopes,true))return {};
            numerator=local_.substitute(numerator,bindings);
            denominator=local_.substitute(denominator,bindings);
            field[axis]=local_.div(numerator,denominator);
            return field[axis];
        };
        auto derivative=read(expression);
        for(unsigned k=0;k<=order;++k) {
            const auto names=local_.symbols(derivative);
            if(std::ranges::any_of(names,[&](const auto& name) {
                return std::ranges::find(present_,name)==present_.end();
            }))break;
            jets_.push_back({derivative,local_.conditions()});
            if(k==order)break;
            auto next=local_.diff(derivative,clock);
            bool smooth=true;
            for(std::size_t i=0;i<field.size();++i) {
                const auto partial=local_.diff(derivative,present[i]);
                if(local_.isZero(partial))continue;
                const auto component=prepareField(i);
                if(!component) {smooth=false;break;}
                next=local_.add(next,local_.mul(partial,component));
            }
            if(!smooth)break;
            derivative=local_.simplify(next);
        }
        local_.clearConditions();
    }

    struct Contact {
        unsigned order;
        Interval derivative;
    };

    std::optional<Contact> certify(const Box& state,const Box& pointState,const Interval& time,const Rational& contact) {
        Substitutions point;
        for(std::size_t i=0;i<pointState.size();++i)if(pointState[i].lower==pointState[i].upper)
            point.emplace(present_[i],local_.rational(pointState[i].lower.str()));
        point.emplace(present_.back(),local_.rational(contact.str()));
        for(unsigned i=0;i<jets_.size();++i) {
            local_.clearConditions();
            const auto& jet=jets_[i];
            if(i>=2)if(const auto range=bound(jet,state,time);range&&eventSign(range)!=0)
                return Contact{i,*range};
            local_.clearConditions();
            if(local_.zero(local_.substitute(jet.formula,point))!="proved")return {};
        }
        return {};
    }

private:
    struct Jet {
        Expr formula;
        std::vector<Condition> guards;
    };
    std::optional<Interval> bound(const Jet& jet,const Box& state,const Interval& time) {
        auto used=local_.symbols(jet.formula);
        for(const auto& guard:jet.guards) {
            const auto names=local_.symbols(guard.expression);
            used.insert(names.begin(),names.end());
        }
        if(used.empty())used.insert(present_.back());
        if(used.size()>4)return {};
        auto variables=Json::array(),lower=Json::array(),upper=Json::array();
        for(const auto& name:used) {
            const auto found=std::ranges::find(present_,name);
            if(found==present_.end())return {};
            const auto axis=static_cast<std::size_t>(found-present_.begin());
            const auto& bound=axis==state.size()?time:state[axis];
            variables.push_back(name);
            lower.push_back(bound.lower.str());
            upper.push_back(bound.upper.str());
        }
        for(const auto& guard:jet.guards)local_.condition(guard.relation,guard.expression);
        try {
            const auto report=executeFlint(local_,{{"entries",Json::array({local_.source(jet.formula)})},
                 {"variables",variables},{"lower",lower},{"upper",upper},{"bits",128}},"certify_range");
            if(!report||report->value("outcome",std::string{})!="enclosed")return {};
            const auto endpoint=[](const Json& entry) -> Rational {
                const Integer exponent(entry.at("exponent2").get<std::string>());
                if(exponent < -12000 || exponent > 12000)
                    throw Error(7,"A delay event derivative exceeds the scalar exponent limit.");
                const auto shift=exponent.convert_to<int>();
                const Integer mantissa(entry.at("mantissa").get<std::string>());
                return shift>=0?Rational(Integer(mantissa<<shift)):Rational(mantissa)/(Integer(1)<<-shift);
            };
            return Interval{endpoint(report->at("bounds").at(0)),endpoint(report->at("bounds").at(1))};
        } catch(const Error& failure) {
            if(failure.status!=1&&failure.status!=2)throw;
            return {};
        }
    }

    ScalarContext local_;
    const std::vector<std::string>& present_;
    std::vector<Jet> jets_;
};
