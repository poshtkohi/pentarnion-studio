// Included after the interval and nonlinear-flow helpers in symbolic_flint.cpp.
namespace propagated_delay_flow {

using nonlinear_flow::StepFailure;

struct HistorySlab {
    Ball firstTime,lastTime,clock;
    Endpoint firstLower,lastUpper;
    Balls first,last,tube,velocity;

    explicit HistorySlab(std::size_t size):first(size),last(size),tube(size),velocity(size) {}
};

struct Sample {
    Balls input,velocity,pastVelocity,arguments;

    Sample(std::size_t size,std::size_t lagCount)
        :input((lagCount+1)*size+1),velocity(size),pastVelocity(lagCount*size),arguments(lagCount) {}
};

class Field {
public:
    Field(ScalarContext& context,const Json& entries,const Json& history,const std::vector<Expr>& lags,
          const std::vector<Expr>& arguments,const std::vector<std::string>& present,
          const std::vector<std::string>& delayed,const Rational& lower,slong bits)
        :context_(context),bits_(bits),size_(entries.size()),lagCount_(lags.size()) {
        auto names=present;
        names.insert(names.end(),delayed.begin(),delayed.end());
        const auto& clock=present.back();
        for(std::size_t i=0;i<lagCount_;++i) {
            lags_.push_back(compile(lags[i],present));
            arguments_.push_back(compile(arguments[i],present));
            for(const auto& key:present)
                argumentDerivatives_.push_back(compile(context_.diff(arguments[i],key),present));
        }
        for(const auto& entry:entries) {
            const auto formula=parse(entry);
            values_.push_back(compile(formula,names));
            for(const auto& key:names)fieldDerivatives_.push_back(compile(context_.diff(formula,key),names));
        }
        for(const auto& entry:history) {
            const auto formula=parse(entry);
            prescribed_.push_back(compile(formula,{clock}));
            prescribedDerivatives_.push_back(compile(context_.diff(formula,clock),{clock}));
        }
        if(!context_.conditions().empty()||context_.approximate())
            throw Error(1,"Validated retarded propagation requires unconditional exact rational polynomials.");
        arb_set_fmpq(lower_.value,lower.value,bits_);
        arb_union(prescribedClock_.value,lower_.value,prescribedClock_.value,bits_);
    }

    bool initial(Balls& state) const {
        const Balls zero(1);
        for(std::size_t i=0;i<size_;++i)
            if(!evaluate(prescribed_[i],zero,state[i].value))return false;
        return true;
    }

    StepFailure step(const Balls& start,const Rational& begin,const Rational& end,Balls& endpoint,
                     Balls& tube,Balls& velocity,Balls& directions,bool& usesPostZero) const {
        Ball firstTime,lastTime,clock,h,offset;
        arb_set_fmpq(firstTime.value,begin.value,bits_);
        arb_set_fmpq(lastTime.value,end.value,bits_);
        arb_union(clock.value,firstTime.value,lastTime.value,bits_);
        Rational length;
        fmpq_sub(length.value,end.value,begin.value);
        arb_set_fmpq(h.value,length.value,bits_);
        arb_union(offset.value,offset.value,h.value,bits_);

        Sample initial(size_,lagCount_),swept(size_,lagCount_);
        if(!sample(start,firstTime.value,firstTime.value,initial))return StepFailure::start_domain;
        Ball prediction;
        for(std::size_t i=0;i<size_;++i) {
            arb_set(prediction.value,start[i].value);
            arb_addmul(prediction.value,offset.value,initial.velocity[i].value,bits_);
            arb_union(tube[i].value,start[i].value,prediction.value,bits_);
            nonlinear_flow::inflate(tube[i].value);
        }

        Balls image(size_);
        for(unsigned trial=0;trial<8;++trial) {
            context_.tick(size_);
            if(!std::all_of(tube.begin(),tube.end(),[](const Ball& item){return nonlinear_flow::bounded(item.value);}))
                return StepFailure::range;
            if(!sample(tube,clock.value,firstTime.value,swept))return StepFailure::tube_domain;
            bool inside=true;
            for(std::size_t i=0;i<size_;++i) {
                arb_set(image[i].value,start[i].value);
                arb_addmul(image[i].value,offset.value,swept.velocity[i].value,bits_);
                inside=inside&&arb_contains(tube[i].value,image[i].value);
            }
            if(inside) {
                const auto result=finish(tube,clock.value,start,h.value,initial,swept,endpoint,directions);
                if(result!=StepFailure::none)return result;
                usesPostZero=std::any_of(swept.arguments.begin(),swept.arguments.end(),
                    [](const Ball& argument){return arb_is_positive(argument.value)!=0;});
                velocity.swap(swept.velocity);
                return StepFailure::none;
            }
            for(std::size_t i=0;i<size_;++i) {
                arb_union(tube[i].value,tube[i].value,image[i].value,bits_);
                nonlinear_flow::inflate(tube[i].value);
            }
        }
        return StepFailure::inclusion;
    }

    void accept(const Rational& begin,const Rational& end,const Balls& start,const Balls& endpoint,
                Balls tube,Balls velocity) {
        auto& slab=slabs_.emplace_back(size_);
        arb_set_fmpq(slab.firstTime.value,begin.value,bits_);
        arb_set_fmpq(slab.lastTime.value,end.value,bits_);
        arf_set_fmpq(slab.firstLower.value,begin.value,bits_,ARF_RND_FLOOR);
        arf_set_fmpq(slab.lastUpper.value,end.value,bits_,ARF_RND_CEIL);
        arb_union(slab.clock.value,slab.firstTime.value,slab.lastTime.value,bits_);
        for(std::size_t i=0;i<size_;++i) {
            arb_set(slab.first[i].value,start[i].value);
            arb_set(slab.last[i].value,endpoint[i].value);
        }
        slab.tube.swap(tube);
        slab.velocity.swap(velocity);
    }

private:
    Expr parse(const Json& entry) const {
        if(!entry.is_string())throw Error(1,"Validated retarded inputs need exact canonical source.");
        return context_.parse(entry.get_ref<const std::string&>());
    }

    IntervalExpression compile(const Expr& expression,const std::vector<std::string>& names) {
        return IntervalExpression(expressionGraph(context_,expression),names,bits_,remaining_);
    }

    bool evaluate(const IntervalExpression& expression,const Balls& input,arb_t result) const {
        return expression.evaluate(context_,input,result,bits_)&&nonlinear_flow::bounded(result);
    }

    Balls coordinates(const Balls& state,arb_srcptr time) const {
        Balls input(size_+1);
        for(std::size_t i=0;i<size_;++i)arb_set(input[i].value,state[i].value);
        arb_set(input.back().value,time);
        return input;
    }

    bool history(arb_srcptr time,std::size_t lagIndex,Sample& result) const {
        const auto base=lagIndex*size_;
        const auto inputBase=size_+1+base;
        Balls query(1);
        bool found=false;
        if(arb_intersection(query[0].value,time,prescribedClock_.value,bits_)) {
            for(std::size_t i=0;i<size_;++i)
                if(!evaluate(prescribed_[i],query,result.input[inputBase+i].value)||
                   !evaluate(prescribedDerivatives_[i],query,result.pastVelocity[base+i].value))
                    return false;
            found=true;
        }

        // Directed rounding of exact time endpoints preserves their ordering.
        // A missed overlap could invalidate the delayed state enclosure.
        Endpoint queryLower,queryUpper;
        arb_get_lbound_arf(queryLower.value,time,bits_);
        arb_get_ubound_arf(queryUpper.value,time,bits_);
        const auto first=std::partition_point(slabs_.begin(),slabs_.end(),
            [&](const HistorySlab& slab){return arf_cmp(slab.lastUpper.value,queryLower.value)<0;});
        Ball leftOffset,rightOffset,forward,backward,value;
        for(auto next=first;next!=slabs_.end()&&arf_cmp(next->firstLower.value,queryUpper.value)<=0;++next) {
            context_.tick(size_);
            if(!arb_intersection(query[0].value,time,next->clock.value,bits_))continue;
            arb_sub(leftOffset.value,query[0].value,next->firstTime.value,bits_);
            arb_sub(rightOffset.value,query[0].value,next->lastTime.value,bits_);
            for(std::size_t i=0;i<size_;++i) {
                arb_set(forward.value,next->first[i].value);
                arb_addmul(forward.value,leftOffset.value,next->velocity[i].value,bits_);
                arb_set(backward.value,next->last[i].value);
                arb_addmul(backward.value,rightOffset.value,next->velocity[i].value,bits_);
                if(!arb_intersection(value.value,forward.value,backward.value,bits_)||
                   !arb_intersection(value.value,value.value,next->tube[i].value,bits_))
                    return false;
                auto& past=result.input[inputBase+i];
                if(found) {
                    arb_union(past.value,past.value,value.value,bits_);
                    arb_union(result.pastVelocity[base+i].value,result.pastVelocity[base+i].value,next->velocity[i].value,bits_);
                } else {
                    arb_set(past.value,value.value);
                    arb_set(result.pastVelocity[base+i].value,next->velocity[i].value);
                }
            }
            found=true;
        }
        return found;
    }

    bool sample(const Balls& state,arb_srcptr clock,arb_srcptr knownThrough,Sample& result) const {
        const auto input=coordinates(state,clock);
        Ball lag;
        for(std::size_t i=0;i<lagCount_;++i) {
            const auto argument=result.arguments[i].value;
            if(!evaluate(lags_[i],input,lag.value)||!arb_is_positive(lag.value)||
               !evaluate(arguments_[i],input,argument)||
               !arb_ge(argument,lower_.value)||!arb_le(argument,knownThrough)||!history(argument,i,result))
                return false;
        }
        for(std::size_t i=0;i<input.size();++i)arb_set(result.input[i].value,input[i].value);
        for(std::size_t i=0;i<size_;++i)
            if(!evaluate(values_[i],result.input,result.velocity[i].value))return false;
        return true;
    }

    StepFailure finish(const Balls& tube,arb_srcptr time,const Balls& start,arb_srcptr h,
                       const Sample& initial,const Sample& swept,Balls& endpoint,Balls& directions) const {
        const auto input=coordinates(tube,time);
        const auto qStride=size_+1;
        Balls qDerivative(lagCount_*qStride);
        for(std::size_t j=0;j<qDerivative.size();++j)
            if(!evaluate(argumentDerivatives_[j],input,qDerivative[j].value))return StepFailure::tube_domain;
        for(std::size_t k=0;k<lagCount_;++k) {
            auto direction=directions[k].value;
            arb_set(direction,qDerivative[k*qStride+size_].value);
            for(std::size_t j=0;j<size_;++j)
                arb_addmul(direction,qDerivative[k*qStride+j].value,swept.velocity[j].value,bits_);
        }

        const auto stride=(lagCount_+1)*size_+1;
        Balls jacobian(stride),lagEffect(lagCount_);
        Ball halfSquare,acceleration,partial,taylor,integral;
        Magnitude stepLength,row,term;
        arb_get_mag(stepLength.value,h);
        arb_mul(halfSquare.value,h,h,bits_);
        arb_mul_2exp_si(halfSquare.value,halfSquare.value,-1);

        for(std::size_t i=0;i<size_;++i) {
            for(std::size_t j=0;j<stride;++j)
                if(!evaluate(fieldDerivatives_[i*stride+j],swept.input,jacobian[j].value))
                    return StepFailure::tube_domain;
            // The already certified history is Lipschitz through every join.
            // The chain rule and integral remainder need derivatives only almost everywhere.
            arb_set(acceleration.value,jacobian[size_].value);
            for(std::size_t k=0;k<lagCount_;++k) {
                auto effect=lagEffect[k].value;
                arb_zero(effect);
                for(std::size_t j=0;j<size_;++j) {
                    const auto index=k*size_+j;
                    arb_addmul(effect,jacobian[size_+1+index].value,swept.pastVelocity[index].value,bits_);
                }
                arb_addmul(acceleration.value,effect,directions[k].value,bits_);
            }
            mag_zero(row.value);
            for(std::size_t j=0;j<size_;++j) {
                arb_set(partial.value,jacobian[j].value);
                for(std::size_t k=0;k<lagCount_;++k)
                    arb_addmul(partial.value,lagEffect[k].value,qDerivative[k*qStride+j].value,bits_);
                arb_get_mag(term.value,partial.value);
                mag_add(row.value,row.value,term.value);
                arb_addmul(acceleration.value,jacobian[j].value,swept.velocity[j].value,bits_);
            }
            mag_mul(row.value,row.value,stepLength.value);
            if(mag_cmp_2exp_si(row.value,0)>=0)return StepFailure::contraction;

            arb_set(taylor.value,start[i].value);
            arb_addmul(taylor.value,h,initial.velocity[i].value,bits_);
            arb_addmul(taylor.value,halfSquare.value,acceleration.value,bits_);
            arb_set(integral.value,start[i].value);
            arb_addmul(integral.value,h,swept.velocity[i].value,bits_);
            if(!nonlinear_flow::bounded(taylor.value)||!nonlinear_flow::bounded(integral.value))
                return StepFailure::range;
            if(!arb_intersection(endpoint[i].value,taylor.value,integral.value,bits_))
                throw Error(4,"The certified delay endpoint enclosures did not intersect.");
        }
        return StepFailure::none;
    }

    ScalarContext& context_;
    slong bits_;
    std::size_t size_,lagCount_;
    std::size_t remaining_=16384;
    std::vector<IntervalExpression> lags_,arguments_,argumentDerivatives_,values_,fieldDerivatives_;
    std::vector<IntervalExpression> prescribed_,prescribedDerivatives_;
    Ball lower_,prescribedClock_;
    std::deque<HistorySlab> slabs_;
};

} // namespace propagated_delay_flow