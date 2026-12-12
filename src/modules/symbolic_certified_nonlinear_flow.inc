// Included after the exact interval and endpoint helpers in symbolic_flint.cpp.
namespace nonlinear_flow {

enum class StepFailure { none, start_domain, tube_domain, inclusion, contraction, range };

std::string_view label(StepFailure failure) {
    switch(failure) {
    case StepFailure::none:return "completed";
    case StepFailure::start_domain:return "initial_domain_unproved";
    case StepFailure::tube_domain:return "tube_domain_unproved";
    case StepFailure::inclusion:return "picard_inclusion_unproved";
    case StepFailure::contraction:return "picard_contraction_unproved";
    case StepFailure::range:return "enclosure_size_limit";
    }
    return "inconclusive";
}

std::string rationalSource(const Rational& value) {
    return flintText(fmpq_get_str(nullptr,10,value.value));
}

bool bounded(const arb_t value) {
    if(!arb_is_finite(value))return false;
    Magnitude magnitude;
    arb_get_mag(magnitude.value,value);
    return mag_cmp_2exp_si(magnitude.value,256)<=0;
}

void inflate(arb_t box) {
    Magnitude radius,scale;
    mag_mul_2exp_si(radius.value,arb_radref(box),-3);
    arb_get_mag(scale.value,box);
    mag_mul_2exp_si(scale.value,scale.value,-32);
    mag_add(radius.value,radius.value,scale.value);
    arb_add_error_mag(box,radius.value);
}

struct Guard {
    std::string relation;
    IntervalExpression expression;
};

class Field {
public:
    Field(ScalarContext& context,const Json& entries,const std::vector<std::string>& variables,bool timeDependent,slong bits)
        : context_(context),bits_(bits),size_(entries.size()),timeDependent_(timeDependent) {
        std::size_t remaining=2048;
        const auto evaluator=[&](const Expr& expression,bool smooth=true) {
            IntervalExpression interval(expressionGraph(context_,expression),variables,bits_,remaining,true);
            if(smooth)interval.requireAnalyticDomain();
            return interval;
        };
        for(const auto& entry:entries) {
            if(!entry.is_string())throw Error(1,"A nonlinear flow component needs exact symbolic source.");
            const auto expression=context_.parse(entry.get_ref<const std::string&>());
            field_.push_back(evaluator(expression));
            for(std::size_t j=0;j<size_;++j)
                jacobian_.push_back(evaluator(context_.diff(expression,variables[j])));
            if(timeDependent_)temporal_.push_back(evaluator(context_.diff(expression,variables.back())));
        }
        for(const auto& condition:context_.conditions()) {
            if(condition.relation!="nonzero"&&condition.relation!="positive"&&condition.relation!="nonnegative")
                throw Error(1,"Validated nonlinear flow supports nonzero, positive and nonnegative source guards.");
            guards_.push_back({condition.relation,evaluator(condition.expression,false)});
        }
        if(context_.approximate())throw Error(1,"Validated nonlinear flow requires an exact real analytic field.");
    }

    StepFailure step(const Balls& start,const Rational& startTime,const Rational& delta,
                     Balls& endpoint,Balls& tube,arf_t contraction,Balls* variation=nullptr) const {
        Ball atStart,atEnd,clock,stepLength,offsets;
        arb_set_fmpq(atStart.value,startTime.value,bits_);
        Rational endTime;
        fmpq_add(endTime.value,startTime.value,delta.value);
        arb_set_fmpq(atEnd.value,endTime.value,bits_);
        arb_union(clock.value,atStart.value,atEnd.value,bits_);
        arb_set_fmpq(stepLength.value,delta.value,bits_);
        arb_union(offsets.value,offsets.value,stepLength.value,bits_);

        Balls atStartInput=coordinates(start,atStart.value),firstSlope(size_);
        if(!defined(atStartInput)||!evaluate(field_,atStartInput,firstSlope))
            return StepFailure::start_domain;
        Ball prediction;
        for(std::size_t i=0;i<size_;++i) {
            arb_set(prediction.value,start[i].value);
            arb_addmul(prediction.value,offsets.value,firstSlope[i].value,bits_);
            arb_union(tube[i].value,start[i].value,prediction.value,bits_);
            inflate(tube[i].value);
        }

        Balls slopes(size_),picard(size_);
        for(std::size_t trial=0;trial<6;++trial) {
            context_.tick(size_);
            if(!std::all_of(tube.begin(),tube.end(),[](const Ball& x){return bounded(x.value);}))
                return StepFailure::range;
            const auto input=coordinates(tube,clock.value);
            if(!defined(input)||!evaluate(field_,input,slopes))
                return StepFailure::tube_domain;

            bool inside=true;
            for(std::size_t i=0;i<size_;++i) {
                arb_set(picard[i].value,start[i].value);
                arb_addmul(picard[i].value,offsets.value,slopes[i].value,bits_);
                inside=inside&&arb_contains(tube[i].value,picard[i].value);
            }
            if(inside)
                return finish(input,start,stepLength.value,firstSlope,slopes,endpoint,contraction,variation);
            for(std::size_t i=0;i<size_;++i) {
                arb_union(tube[i].value,tube[i].value,picard[i].value,bits_);
                inflate(tube[i].value);
            }
        }
        return StepFailure::inclusion;
    }

private:
    Balls coordinates(const Balls& state,const arb_t clock) const {
        Balls input(size_+(timeDependent_?1:0));
        for(std::size_t i=0;i<size_;++i)arb_set(input[i].value,state[i].value);
        if(timeDependent_)arb_set(input.back().value,clock);
        return input;
    }

    bool evaluate(const std::vector<IntervalExpression>& expressions,const Balls& coordinates,Balls& result) const {
        for(std::size_t i=0;i<expressions.size();++i)
            if(!expressions[i].evaluate(context_,coordinates,result[i].value,bits_)||!bounded(result[i].value))
                return false;
        return true;
    }

    bool defined(const Balls& coordinates) const {
        Ball value;
        for(const auto& guard:guards_) {
            if(!guard.expression.evaluate(context_,coordinates,value.value,bits_))return false;
            const bool holds=guard.relation=="nonzero"?arb_is_nonzero(value.value):
                guard.relation=="positive"?arb_is_positive(value.value):arb_is_nonnegative(value.value);
            if(!holds)return false;
        }
        return true;
    }

    bool localVariation(const Balls& jacobian,const arb_t stepLength,arf_srcptr contraction,Balls& endpoint) const {
        Ball q,complement,radius;
        arb_set_arf(q.value,contraction);
        arb_one(complement.value);
        arb_sub(complement.value,complement.value,q.value,bits_);
        if(!arb_is_positive(complement.value))return false;
        arb_div(radius.value,q.value,complement.value,bits_);
        if(!bounded(radius.value))return false;
        Magnitude error;
        arb_get_mag(error.value,radius.value);

        // For V'=J V, V(0)=I, the same strict contraction q bounds
        // the full-slab norm of V-I by q/(1-q). Then integrate J V.
        Balls tube(size_*size_);
        for(std::size_t row=0;row<size_;++row)
            for(std::size_t col=0;col<size_;++col) {
                auto& value=tube[row*size_+col];
                if(row==col)arb_one(value.value);
                arb_add_error_mag(value.value,error.value);
            }
        for(std::size_t row=0;row<size_;++row)
            for(std::size_t col=0;col<size_;++col) {
                Ball slope;
                for(std::size_t k=0;k<size_;++k)
                    arb_addmul(slope.value,jacobian[row*size_+k].value,tube[k*size_+col].value,bits_);
                auto& value=endpoint[row*size_+col];
                if(row==col)arb_one(value.value);
                arb_addmul(value.value,stepLength,slope.value,bits_);
                if(!bounded(value.value))return false;
            }
        context_.tick(size_*size_*size_);
        return true;
    }

    StepFailure finish(const Balls& input,const Balls& start,const arb_t stepLength,const Balls& firstSlope,
                       const Balls& slopes,Balls& endpoint,arf_t contraction,Balls* variation) const {
        Balls jacobian(size_*size_),timeDerivative(temporal_.size());
        if(!evaluate(jacobian_,input,jacobian)||!evaluate(temporal_,input,timeDerivative))
            return StepFailure::tube_domain;

        // On this closed tube, Picard maps each initial-value problem into
        // itself. The strict bound |h| max_i sum_j |dF_i/dx_j| < 1 makes
        // the map a contraction on continuous paths in that tube.
        Magnitude h,row,term,maximum;
        arb_get_mag(h.value,stepLength);
        for(std::size_t i=0;i<size_;++i) {
            mag_zero(row.value);
            for(std::size_t j=0;j<size_;++j) {
                arb_get_mag(term.value,jacobian[i*size_+j].value);
                mag_add(row.value,row.value,term.value);
            }
            mag_mul(row.value,row.value,h.value);
            if(mag_cmp_2exp_si(row.value,0)>=0)return StepFailure::contraction;
            if(mag_cmp(row.value,maximum.value)>0)mag_set(maximum.value,row.value);
        }
        arf_set_mag(contraction,maximum.value);

        // f_t + J f bounds x'' along the certified path. Intersect the
        // integral and second-order Taylor endpoint bounds.
        Ball halfSquare,acceleration,taylor,integral;
        arb_mul(halfSquare.value,stepLength,stepLength,bits_);
        arb_mul_2exp_si(halfSquare.value,halfSquare.value,-1);
        for(std::size_t i=0;i<size_;++i) {
            if(timeDependent_)arb_set(acceleration.value,timeDerivative[i].value);
            else arb_zero(acceleration.value);
            for(std::size_t j=0;j<size_;++j)
                arb_addmul(acceleration.value,jacobian[i*size_+j].value,slopes[j].value,bits_);
            arb_set(taylor.value,start[i].value);
            arb_addmul(taylor.value,stepLength,firstSlope[i].value,bits_);
            arb_addmul(taylor.value,halfSquare.value,acceleration.value,bits_);
            arb_set(integral.value,start[i].value);
            arb_addmul(integral.value,stepLength,slopes[i].value,bits_);
            if(!bounded(taylor.value)||!bounded(integral.value))return StepFailure::range;
            if(!arb_intersection(endpoint[i].value,taylor.value,integral.value,bits_))
                throw Error(4,"The certified nonlinear flow endpoint enclosures failed their consistency check.");
        }
        if(variation&&!localVariation(jacobian,stepLength,contraction,*variation))
            return StepFailure::range;
        return StepFailure::none;
    }

    ScalarContext& context_;
    slong bits_;
    std::size_t size_;
    bool timeDependent_;
    std::vector<IntervalExpression> field_,jacobian_,temporal_;
    std::vector<Guard> guards_;
};

bool composeVariation(Balls& accumulated,const Balls& local,std::size_t n,slong bits) {
    Balls composed(n*n);
    for(std::size_t row=0;row<n;++row)
        for(std::size_t col=0;col<n;++col) {
            auto& value=composed[row*n+col];
            for(std::size_t k=0;k<n;++k)
                arb_addmul(value.value,local[row*n+k].value,accumulated[k*n+col].value,bits);
            if(!bounded(value.value))return false;
        }
    accumulated.swap(composed);
    return true;
}

Json certify(ScalarContext& context,const Json& request) {
    const auto variables=request.at("variables").get<std::vector<std::string>>();
    const auto& entries=request.at("entries");
    const auto count=entries.size();
    const auto& initial=request.at("initial");
    const auto width=request.value("initial_columns",std::size_t{});
    const auto bits=request.value("bits",std::size_t{128});
    const auto pieces=request.value("pieces",std::size_t{16});
    const auto maxSteps=request.value("max_steps",std::size_t{128});
    const auto maxHalvings=request.value("max_halvings",std::size_t{8});
    const auto timeFlag=request.value("non_autonomous",0);
    const auto variationFlag=request.value("variational",0);
    if(context.complex()||context.approximate()||!entries.is_array()||count<1||count>6||
       (timeFlag!=0&&timeFlag!=1)||(variationFlag!=0&&variationFlag!=1)||
       variables.size()!=count+static_cast<std::size_t>(timeFlag)||
       (width!=1&&width!=2)||!initial.is_array()||initial.size()!=count*width||
       bits<32||bits>1024||pieces<1||pieces>64||maxSteps<1||maxSteps>256||maxHalvings>20)
        throw Error(1,"Validated nonlinear flow requires 1..6 real states, exact initial data, 32..1024 bits, 1..64 pieces, at most 256 attempts, 0..20 halvings, and variational=0 or 1.");
    auto sorted=variables;
    std::sort(sorted.begin(),sorted.end());
    if(std::adjacent_find(sorted.begin(),sorted.end())!=sorted.end())
        throw Error(1,"Validated nonlinear flow variables must be distinct.");
    for(const auto& variable:variables)(void)context.variable(variable);

    const auto precision=static_cast<slong>(bits);
    const auto exactRead=[&](const Json& source,fmpq_t value) {readRational(context,source,value,1024);};
    Rational now,duration,baseStep,target;
    if(request.contains("t0"))exactRead(request.at("t0"),now.value);
    exactRead(request.at("time"),duration.value);
    if(fmpq_is_zero(duration.value))throw Error(1,"Validated nonlinear flow needs a nonzero elapsed time.");
    fmpq_add(target.value,now.value,duration.value);
    Rational divisor;
    fmpq_set_si(divisor.value,static_cast<slong>(pieces),1);
    fmpq_div(baseStep.value,duration.value,divisor.value);

    Box initialBox(count);
    for(std::size_t i=0;i<count;++i) {
        exactRead(initial.at(i*width),initialBox[i].lower.value);
        exactRead(initial.at(i*width+width-1),initialBox[i].upper.value);
        if(fmpq_cmp(initialBox[i].lower.value,initialBox[i].upper.value)>0)
            throw Error(1,"Each initial lower bound must not exceed its upper bound.");
    }
    const Field field(context,entries,variables,timeFlag==1,precision);
    auto current=std::move(Enclosure(initialBox,precision).box);
    Balls variation(variationFlag?count*count:0);
    if(variationFlag)
        for(std::size_t i=0;i<count;++i)arb_one(variation[i*count+i].value);
    if(!std::all_of(current.begin(),current.end(),[](const Ball& x){return bounded(x.value);}))
        throw Error(7,"The initial nonlinear flow box exceeds the validated magnitude budget.");

    auto result=base("rigorous_nonlinear_flow_enclosure","partial");
    result["state_count"]=count;
    result["working_precision_bits"]=bits;
    result["method"]="Interval Picard contraction and second-order Taylor endpoint bounds";
    result["target_time"]=rationalSource(target);
    result["input"]=request;
    result["slabs"]=Json::array();
    result["variational_verified"]=0;
    std::size_t attempts=0;
    const auto summary=[&] {
        result["steps_attempted"]=attempts;
        result["certified_steps"]=result["slabs"].size();
        result["certified_time"]=rationalSource(now);
        result["last_certified_bounds"]=bounds(current,precision);
        if(variationFlag) {
            auto values=Json::array();
            for(const auto& entry:variation)appendMatrixInterval(context,values,entry.value,precision+16);
            result["variation_bounds"]=bounds(variation,precision);
            result["variation_entries"]=std::move(values);
            result["variation_rows"]=count*count;
            result["variation_columns"]=2;
        }
    };
    const auto unresolved=[&](std::string_view termination) {
        summary();
        result["execution"]="partial";
        result["outcome"]="inconclusive";
        result["termination"]=termination;
        result["evidence"]=result["slabs"].empty()?"unchecked":"interval_certified_prefix";
        result["text"]="Only the reported prefix has certified flow bounds.";
        return result;
    };

    struct Piece { Rational size; std::size_t halvings; };
    for(std::size_t piece=0;piece<pieces;++piece) {
        std::vector<Piece> pending{{baseStep,0}};
        while(!pending.empty()) {
            if(attempts>=maxSteps)return unresolved("step_budget_exhausted");
            const auto trial=pending.back();
            pending.pop_back();
            ++attempts;
            Balls endpoint(count),tube(count);
            Endpoint contraction;
            Balls local(variation.size());
            auto failure=field.step(current,now,trial.size,endpoint,tube,contraction.value,variationFlag?&local:nullptr);
            if(variationFlag&&failure==StepFailure::none) {
                context.tick(count*count*count);
                if(!composeVariation(variation,local,count,precision))failure=StepFailure::range;
            }
            if(failure!=StepFailure::none) {
                if(failure==StepFailure::start_domain||trial.halvings>=maxHalvings)return unresolved(label(failure));
                Rational half;
                fmpq_div_2exp(half.value,trial.size.value,1);
                pending.push_back({half,trial.halvings+1});
                pending.push_back({half,trial.halvings+1});
                continue;
            }

            const auto from=rationalSource(now);
            fmpq_add(now.value,now.value,trial.size.value);
            result["slabs"].push_back({{"from",from},{"to",rationalSource(now)},
                {"tube_bounds",bounds(tube,precision)},{"endpoint_bounds",bounds(endpoint,precision)},
                {"contraction_upper",dyadic(contraction)}});
            if(variationFlag)result["slabs"].back()["local_variation_bounds"]=bounds(local,precision);
            current=std::move(endpoint);
        }
    }
    if(!fmpq_equal(now.value,target.value))throw Error(4,"The certified slabs failed exact coverage of the requested time.");
    summary();
    auto values=Json::array();
    for(const auto& state:current)appendMatrixInterval(context,values,state.value,precision+16);
    result["execution"]="completed";
    result["coverage"]="complete_for_declared_scope";
    result["outcome"]="enclosed";
    result["termination"]="completed";
    result["variational_verified"]=variationFlag;
    result["evidence"]="interval_certified";
    result["verification"]="interval_certified";
    result["rows"]=count;
    result["columns"]=2;
    result["entries"]=std::move(values);
    result["conditions"]=Json::array();
    result["text"]="Certified nonlinear endpoint bounds. Each row gives lower and upper bounds for one state.";
    return result;
}
} // namespace nonlinear_flow
