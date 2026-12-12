namespace certified_delay_events {

constexpr std::size_t maxEvents=256;
constexpr unsigned maxDegree=16;

unsigned polynomialDegree(const Polynomial& polynomial) {
    return polynomial.empty()?0:degree(polynomial.rbegin()->first);
}

int valueSign(const Rational& value) {return (value>0)-(value<0);}

int sideSign(Ring& ring,Polynomial polynomial,const Rational& point,int side) {
    int sign=1;
    while(!polynomial.empty()) {
        if(const auto value=valueSign(atPoint(ring,polynomial,point));value!=0)return sign*value;
        polynomial=ring.derivative(polynomial,0);
        sign*=side;
    }
    throw Error(4,"A stationary sign test unexpectedly encountered the zero polynomial.");
}

Rational exactConstant(Ring& ring,const Json& value) {
    const auto polynomial=ring.polynomial(value);
    if(polynomialDegree(polynomial)!=0)throw Error(1,"Use rational constants for event interval endpoints and source times.");
    return atPoint(ring,polynomial,0);
}

Polynomial radical(Ring& ring,const Polynomial& polynomial) {
    const auto monic=ring.monic(polynomial);
    return ring.exactQuotient(monic,ring.gcd(monic,ring.derivative(monic,0)));
}

bool positiveLag(Ring& ring,const Polynomial& lag,const Rational& lower,const Rational& upper) {
    if(atPoint(ring,lag,lower)<=0||atPoint(ring,lag,upper)<=0)return false;
    if(polynomialDegree(lag)==0)return true;
    const auto sequence=sturmSequence(ring,radical(ring,lag));
    return variations(ring,sequence,lower)==variations(ring,sequence,upper);
}

struct Event {
    Rational lower,upper;
    unsigned multiplicity;
    int leftSign,rightSign;
    std::size_t lag,source;
};

void isolate(Ring& ring,const Polynomial& equation,const Polynomial& time,const Rational& lower,
             const Rational& upper,const Rational& width,std::size_t lag,std::size_t source,
             std::vector<Event>& events) {
    const auto d=polynomialDegree(equation);
    if(d==0)return;
    auto squarefree=radical(ring,equation);
    const auto factors=squareFree(ring,ring.monic(equation));
    const auto& powers=factors.at("multiplicities");
    std::vector<Polynomial> polynomials;
    std::vector<Sturm> sequences;
    for(const auto& factor:factors.at("entries")) {
        polynomials.push_back(ring.polynomial(factor));
        sequences.push_back(sturmSequence(ring,polynomials.back()));
    }

    const auto append=[&](const Rational& left,const Rational& right,bool atLower,bool atUpper) {
        unsigned multiplicity=0;
        for(std::size_t i=0;i<polynomials.size();++i) {
            // Variations count roots in (left,right]. The only possible root at right
            // is a previously extracted upper endpoint and must be subtracted.
            const bool belongs=left==right?atPoint(ring,polynomials[i],left)==0:
                variations(ring,sequences[i],left)>variations(ring,sequences[i],right)+
                    static_cast<std::size_t>(atPoint(ring,polynomials[i],right)==0);
            if(!belongs)continue;
            if(multiplicity)throw Error(4,"An isolated delay event belongs to two multiplicity factors.");
            multiplicity=powers.at(i).get<unsigned>();
        }
        if(!multiplicity)throw Error(4,"An isolated delay event has no verified multiplicity factor.");
        const int signLeft=atLower?0:sideSign(ring,equation,left,atUpper?-1:1);
        const int signRight=atUpper?0:sideSign(ring,equation,right,atLower?1:-1);
        if(signLeft&&signRight&&((signLeft!=signRight)!=(multiplicity%2!=0)))
            throw Error(4,"Delay event orientation disagrees with its verified multiplicity.");
        if(events.size()==maxEvents)throw Error(7,"Certified delay events exceed the 256-event output limit.");
        events.push_back({left,right,multiplicity,signLeft,signRight,lag,source});
    };

    const auto removeEndpoint=[&](const Rational& endpoint,bool atLower) {
        if(atPoint(ring,squarefree,endpoint)!=0)return;
        auto linear=time;
        ring.addScaled(linear,ring.constant(endpoint),{},-1);
        squarefree=ring.exactQuotient(squarefree,linear);
        append(endpoint,endpoint,atLower,!atLower);
    };
    removeEndpoint(lower,true);
    removeEndpoint(upper,false);
    if(polynomialDegree(squarefree)==0)return;

    const auto sequence=sturmSequence(ring,squarefree);
    struct Interval {Rational left,right;std::size_t leftVariations,rightVariations;};
    const auto leftCount=variations(ring,sequence,lower),rightCount=variations(ring,sequence,upper);
    if(leftCount<rightCount||leftCount-rightCount>d)
        throw Error(4,"The certified delay event count failed its degree bound.");
    const auto previousCount=events.size();
    std::vector<Interval> pending{{lower,upper,leftCount,rightCount}};
    while(!pending.empty()) {
        ring.context.tick();
        auto interval=std::move(pending.back());
        pending.pop_back();
        const auto count=interval.leftVariations-interval.rightVariations;
        if(!count)continue;
        const Rational span=interval.right-interval.left;
        if(count==1&&span<=width) {
            append(interval.left,interval.right,false,false);
            continue;
        }
        Rational middle=(interval.left+interval.right)/2;
        for(unsigned attempt=0;atPoint(ring,squarefree,middle)==0;++attempt) {
            if(attempt>d)throw Error(4,"Unable to choose a nonroot delay event split.");
            middle=interval.left+span*Rational(d+2+attempt)/(3*(d+2));
            checkCoefficient(middle);
        }
        const auto center=variations(ring,sequence,middle);
        if(center>interval.leftVariations||center<interval.rightVariations)
            throw Error(4,"Certified delay event variation counts are inconsistent.");
        pending.push_back({middle,interval.right,center,interval.rightVariations});
        pending.push_back({interval.left,std::move(middle),interval.leftVariations,center});
    }
    if(events.size()-previousCount!=leftCount-rightCount)
        throw Error(4,"Certified delay event isolation did not cover every interior root.");
}

Json compute(Ring& ring,const Json& request) {
    const auto& entries=request.at("entries");
    const auto& sources=request.at("sources");
    const auto bits=request.value("bits",32u);
    if(ring.ids.size()!=1||ring.context.complex()||ring.context.approximate()||!ring.context.conditions().empty()||
       !entries.is_array()||entries.empty()||entries.size()>8||!sources.is_array()||sources.empty()||sources.size()>32||
       bits<1||bits>48)
        throw Error(1,"Use 1 to 8 exact lag polynomials, 1 to 32 source times, one real time symbol and 1 to 48 bits.");
    const auto lower=exactConstant(ring,request.at("lower"));
    const auto upper=exactConstant(ring,request.at("upper"));
    if(lower>=upper)throw Error(1,"Use strictly increasing rational interval endpoints.");
    const Rational width=Rational(1)/(Integer(1)<<bits);
    std::vector<Rational> sourceTimes;
    for(const auto& source:sources) {
        const auto time=exactConstant(ring,source);
        if(std::ranges::find(sourceTimes,time)!=sourceTimes.end())
            throw Error(1,"Certified delay event source times must be distinct.");
        sourceTimes.push_back(time);
    }

    auto report=status("positivity_and_exact_sturm_counts_verified","complete_for_supplied_polynomial_lags_and_sources");
    auto lags=Json::array();
    std::vector<Polynomial> polynomials;
    std::size_t invalid=0;
    for(const auto& entry:entries) {
        auto lag=ring.polynomial(entry);
        if(polynomialDegree(lag)>maxDegree)throw Error(7,"A certified delay lag exceeds degree 16.");
        const bool positive=positiveLag(ring,lag,lower,upper);
        lags.push_back({{"lag",polynomials.size()+1},{"strictly_positive",positive},
                            {"polynomial",ring.source(lag)}});
        invalid+=!positive;
        polynomials.push_back(std::move(lag));
    }
    if(!ring.context.conditions().empty()||ring.context.approximate())
        throw Error(1,"Certified event isolation requires unconditional exact rational polynomials.");
    report["lags"]=std::move(lags);
    report["invalid_lag_count"]=invalid;
    report["scope"]="closed exact-time interval with supplied positive polynomial lag maps along an exact trajectory";
    if(invalid) {
        report["execution"]="partial";
        report["verification"]="strict_lag_positivity_failed";
        report["coverage"]="invalid_lag_in_declared_interval";
        report["diagnostic"]="A lag is zero or negative somewhere in the declared interval.";
        return report;
    }

    Monomial variable{};
    variable[0]=1;
    auto time=ring.zero();
    ring.addTerm(time,variable,1);
    std::vector<Event> events;
    auto pairs=Json::array(),continuous=Json::array();
    for(std::size_t i=0;i<polynomials.size();++i) {
        auto argument=time;
        ring.addScaled(argument,polynomials[i],{},-1);
        for(std::size_t j=0;j<sourceTimes.size();++j) {
            ring.context.tick();
            auto equation=argument;
            ring.addScaled(equation,ring.constant(sourceTimes[j]),{},-1);
            auto pair=Json{{"lag",i+1},{"source",sourceTimes[j].str()}};
            if(equation.empty()) {
                pair["status"]="continuous_contact";
                continuous.push_back({{"lag",i+1},{"source",sourceTimes[j].str()},
                                      {"lower",lower.str()},{"upper",upper.str()}});
            } else {
                const auto first=events.size();
                isolate(ring,equation,time,lower,upper,width,i,j,events);
                pair["status"]="isolated_events_counted";
                pair["event_count"]=events.size()-first;
            }
            pairs.push_back(std::move(pair));
        }
    }

    std::ranges::sort(events,[](const auto& a,const auto& b) {
        return std::tie(a.lower,a.upper,a.lag,a.source)<std::tie(b.lower,b.upper,b.lag,b.source);
    });
    std::size_t group=0,groupSize=0,overlaps=0;
    Rational groupUpper;
    auto rows=Json::array(),output=Json::array();
    for(const auto& event:events) {
        if(group==0||event.lower>groupUpper) {
            ++group;
            groupSize=0;
            groupUpper=event.upper;
        }
        if(++groupSize==2)++overlaps;
        groupUpper=std::max(groupUpper,event.upper);
        const auto& source=sourceTimes[event.source];
        for(const auto& item:{Rational(event.lag+1),source,event.lower,event.upper,Rational(event.multiplicity),
                             Rational(event.leftSign),Rational(event.rightSign),Rational(group)})
            rows.push_back(item.str());
        output.push_back({{"lag",event.lag+1},{"source",source.str()},{"lower",event.lower.str()},
                          {"upper",event.upper.str()},{"multiplicity",event.multiplicity},
                          {"kind",event.multiplicity%2?"crossing":"grazing"},{"order_group",group}});
    }
    report["entries"]=std::move(rows);
    report["rows"]=events.size();
    report["columns"]=8;
    report["events"]=std::move(output);
    report["pairs"]=std::move(pairs);
    report["continuous_contact_count"]=continuous.size();
    report["continuous_contacts"]=std::move(continuous);
    report["event_count"]=events.size();
    report["ordering_groups"]=group;
    report["overlap_groups"]=overlaps;
    report["evidence"]="exact_square_free_multiplicity_and_sturm_isolation";
    report["text"]=std::to_string(events.size())+" isolated delay events and "+
        std::to_string(report.at("continuous_contact_count").get<std::size_t>())+" continuous contacts.";
    return report;
}

} // namespace certified_delay_events
