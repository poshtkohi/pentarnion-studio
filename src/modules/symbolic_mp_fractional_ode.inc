// MPFR Caputo product integration. The scalar tape and pivoted factors come
// from symbolic_mp_ode.inc. Points in a checkpoint keep the guard bits.
#ifdef PENTA_HAVE_MPFR
namespace {
using FractionalJson = nlohmann::json;
constexpr std::size_t mpFractionalMaximumSteps=20000, mpFractionalMaximumCells=65536;
constexpr unsigned mpFractionalGuardBits=56;

class MpFractionalWeights {
public:
    MpFractionalWeights(ScalarContext& context, mpfr_srcptr alpha, mpfr_srcptr h,
                        std::size_t count, unsigned bits)
        : predictor(mpOdeVector(count,bits)), corrector(mpOdeVector(count,bits)),
          endpoint(mpOdeVector(count,bits)), predictorScale(bits), endpointScale(bits) {
        MpFloat x(bits), log(bits), alphaPlus(bits), up(bits), down(bits), power(bits), term(bits);
        mpfr_add_ui(alphaPlus.value,alpha,1,rounding);
        mpfr_gamma(term.value,alphaPlus.value,rounding);
        mpfr_pow(predictorScale.value,h,alpha,rounding);
        mpfr_div(predictorScale.value,predictorScale.value,term.value,rounding);
        mpfr_div(endpointScale.value,predictorScale.value,alphaPlus.value,rounding);
        validatePoint(endpointScale.value);
        if(mpfr_sgn(endpointScale.value)<=0)
            throw Error(2,"The Caputo prefactor vanished at working precision.");
        mpfr_set_ui(predictor[0].value,1,rounding);
        mpfr_set(endpoint[0].value,alpha,rounding);

        for(std::size_t k=1;k<count;++k) {
            context.tick(48*(1+bits/128));
            mpfr_set_ui(x.value,k,rounding);
            mpfr_pow(power.value,x.value,alpha,rounding);
            mpfr_ui_div(x.value,1,x.value,rounding);
            mpfr_log1p(log.value,x.value,rounding);
            mpfr_mul(log.value,log.value,alpha,rounding);
            mpfr_expm1(up.value,log.value,rounding);
            mpfr_mul(predictor[k].value,power.value,up.value,rounding);

            // Subtract the affine power before forming the second difference.
            // The remaining terms carry alpha even for very small orders.
            mpfr_add_ui(term.value,x.value,1,rounding);
            mpfr_mul(up.value,up.value,term.value,rounding);
            if(k>1) {
                mpfr_neg(term.value,x.value,rounding);
                mpfr_log1p(log.value,term.value,rounding);
                mpfr_mul(log.value,log.value,alpha,rounding);
                mpfr_expm1(down.value,log.value,rounding);
                mpfr_ui_sub(term.value,1,x.value,rounding);
                mpfr_fma(up.value,down.value,term.value,up.value,rounding);
            }
            mpfr_mul_ui(term.value,power.value,k,rounding);
            mpfr_mul(corrector[k].value,term.value,up.value,rounding);

            // a_0=(k+1)^alpha * [alpha+k*expm1(alpha*log(k/(k+1)))].
            mpfr_set_ui(term.value,k+1,rounding);
            mpfr_pow(power.value,term.value,alpha,rounding);
            mpfr_si_div(x.value,-1,term.value,rounding);
            mpfr_log1p(log.value,x.value,rounding);
            mpfr_mul(log.value,log.value,alpha,rounding);
            mpfr_expm1(up.value,log.value,rounding);
            mpfr_set_ui(term.value,k,rounding);
            mpfr_fma(up.value,up.value,term.value,alpha,rounding);
            mpfr_mul(endpoint[k].value,power.value,up.value,rounding);
            for(const auto value:{predictor[k].value,corrector[k].value,endpoint[k].value}) {
                validatePoint(value);
                if(mpfr_sgn(value)<=0)
                    throw Error(2,"A positive Caputo weight vanished at working precision.");
            }
        }
    }

    MpOdeVector predictor,corrector,endpoint;
    MpFloat predictorScale,endpointScale;
};

struct MpFractionalHistory {
    MpOdeVector states,rates,times;
    std::string outcome="completed",diagnostic;
    std::size_t work=0,nonlinearIterations=0,discreteConvergences=0;
    unsigned bits;

    void append(mpfr_srcptr time,const MpOdeVector& state,const MpOdeVector& rate) {
        times.emplace_back(bits);
        mpfr_set(times.back().value,time,rounding);
        for(std::size_t k=0;k<state.size();++k) {
            states.emplace_back(bits);
            rates.emplace_back(bits);
            mpfr_set(states.back().value,state[k].value,rounding);
            mpfr_set(rates.back().value,rate[k].value,rounding);
        }
    }
};

MpOdeVector fractionalGrid(ScalarContext& context,mpfr_srcptr t0,mpfr_srcptr step,
                           std::size_t nodes,unsigned bits) {
    auto grid=mpOdeVector(nodes,bits);
    MpFloat index(bits);
    for(std::size_t i=0;i<nodes;++i) {
        context.tick(2);
        mpfr_set_ui(index.value,i,rounding);
        mpfr_fma(grid[i].value,index.value,step,t0,rounding);
        validatePoint(grid[i].value);
        if(i&&mpfr_cmp(grid[i].value,grid[i-1].value)<=0)
            throw Error(1,"MPFR Caputo time nodes are not strictly increasing at working precision.");
    }
    return grid;
}

class MpFractionalField {
public:
    MpFractionalField(ScalarContext& context,unsigned bits,const std::vector<Expr>& equations,
                      const std::vector<std::string>& states,
                      const std::map<std::string,std::size_t>& coordinates,
                      const Substitutions& parameters,bool implicit)
        : field_(context,bits,equations,coordinates,parameters,context.conditions()),
          binding_(mpOdeVector(states.size()+1,bits)) {
        if(implicit) {
            auto jacobian=std::vector<Expr>{};
            for(const auto& equation:equations)
                for(const auto& state:states)jacobian.push_back(context.diff(equation,state));
            jacobian_.emplace(context,bits,jacobian,coordinates,parameters,context.conditions());
        }
    }

    void rate(mpfr_srcptr time,const MpOdeVector& state,MpOdeVector& result) {
        bind(time,state);
        ++rateCalls;
        field_.run(binding_,result);
    }

    void linearize(mpfr_srcptr time,const MpOdeVector& state,MpOdeVector& result) {
        bind(time,state);
        ++jacobianCalls;
        jacobian_->run(binding_,result);
    }

    std::size_t rateCalls=0,jacobianCalls=0;
private:
    void bind(mpfr_srcptr time,const MpOdeVector& state) {
        mpfr_set(binding_[0].value,time,rounding);
        for(std::size_t k=0;k<state.size();++k)mpfr_set(binding_[k+1].value,state[k].value,rounding);
    }
    MpOdeTape field_;
    MpOdeVector binding_;
    std::optional<MpOdeTape> jacobian_;
};

class MpFractionalStepper {
public:
    MpFractionalStepper(ScalarContext& context,MpFractionalField& field,std::size_t dimension,
                        unsigned bits,mpfr_srcptr absolute,mpfr_srcptr relative,std::size_t maximumNewton,
                        std::size_t maximumHalvings)
        : context_(context),field_(field),n_(dimension),bits_(bits),atol_(absolute),rtol_(relative),
          maximumNewton_(maximumNewton),maximumHalvings_(maximumHalvings),factors_(n_,bits_),
          known_(mpOdeVector(n_,bits_)),trial_(mpOdeVector(n_,bits_)),trialRate_(mpOdeVector(n_,bits_)),
          residual_(mpOdeVector(n_,bits_)),trialResidual_(mpOdeVector(n_,bits_)),
          correction_(mpOdeVector(n_,bits_)),currentNorm_(bits_),trialNorm_(bits_),scale_(bits_),
          tmp_(bits_),pivotTolerance_(bits_),factorScale_(bits_),roundoff_(bits_) {}

    bool step(MpFractionalHistory& history,const MpFractionalWeights& weights,mpfr_srcptr time,
              MpOdeVector& state,MpOdeVector& rate,bool implicit) {
        const auto previous=history.times.size()-1;
        for(std::size_t j=0;j<n_;++j) {
            mpfr_set_zero(state[j].value,1);
            mpfr_set_zero(known_[j].value,1);
        }
        for(std::size_t j=0;j<=previous;++j) {
            const auto work=n_*4*(1+bits_/128);
            context_.tick(work);
            history.work+=work;
            const auto predict=weights.predictor[previous-j].value;
            const mpfr_srcptr correct=j?weights.corrector[previous-j+1].value:weights.endpoint[previous].value;
            for(std::size_t k=0;k<n_;++k) {
                const auto value=history.rates[j*n_+k].value;
                mpfr_fma(state[k].value,predict,value,state[k].value,rounding);
                mpfr_fma(known_[k].value,correct,value,known_[k].value,rounding);
            }
        }
        for(std::size_t k=0;k<n_;++k) {
            const auto x0=history.states[k].value;
            mpfr_fma(state[k].value,weights.predictorScale.value,state[k].value,x0,rounding);
            mpfr_fma(known_[k].value,weights.endpointScale.value,known_[k].value,x0,rounding);
            validatePoint(state[k].value);
            validatePoint(known_[k].value);
        }
        if(!implicit) {
            field_.rate(time,state,rate);
            for(std::size_t k=0;k<n_;++k)
                mpfr_fma(state[k].value,weights.endpointScale.value,rate[k].value,known_[k].value,rounding);
            field_.rate(time,state,rate);
            return true;
        }
        const auto coefficient=weights.endpointScale.value;
        if(!attempt(time,state,rate,coefficient,residual_,currentNorm_)) {
            for(std::size_t k=0;k<n_;++k)
                mpfr_set(state[k].value,history.states[previous*n_+k].value,rounding);
            if(!attempt(time,state,rate,coefficient,residual_,currentNorm_)) {
                history.diagnostic="Neither the predictor nor previous state admits the endpoint field.";
                return false;
            }
        }
        for(std::size_t iteration=0;iteration<=maximumNewton_;++iteration) {
            if(mpfr_zero_p(currentNorm_.value))return true;
            if(iteration==maximumNewton_)break;
            ++history.nonlinearIterations;
            factors_.reset();
            field_.linearize(time,state,factors_.values);
            mpfr_set_zero(factorScale_.value,1);
            for(std::size_t row=0;row<n_;++row)
                for(std::size_t col=0;col<n_;++col) {
                    auto entry=factors_.values[row*n_+col].value;
                    mpfr_mul(entry,entry,coefficient,rounding);
                    mpfr_ui_sub(entry,row==col?1:0,entry,rounding);
                    mpfr_abs(tmp_.value,entry,rounding);
                    mpfr_max(factorScale_.value,factorScale_.value,tmp_.value,rounding);
                }
            mpLinearRankThreshold(pivotTolerance_.value,roundoff_.value,factorScale_.value,bits_,n_);
            factors_.factor(context_,pivotTolerance_.value);
            if(factors_.numericalRank!=n_) {
                history.diagnostic="The implicit endpoint Jacobian is numerically singular.";
                return false;
            }
            factors_.solve(context_,residual_,1,correction_);
            mpfr_set_zero(trialNorm_.value,1);
            for(std::size_t k=0;k<n_;++k)
                accumulateScaled(trialNorm_.value,correction_[k].value,state[k].value,known_[k].value);
            if(mpfr_cmp_ui(currentNorm_.value,1)<=0&&mpfr_cmp_ui(trialNorm_.value,1)<=0)return true;
            bool decreased=false;
            for(std::size_t damping=0;damping<=maximumHalvings_;++damping) {
                context_.tick(n_);
                for(std::size_t k=0;k<n_;++k) {
                    mpfr_div_2ui(tmp_.value,correction_[k].value,damping,rounding);
                    mpfr_sub(trial_[k].value,state[k].value,tmp_.value,rounding);
                }
                // Compare residuals on the same scale before judging convergence
                // at the accepted state.
                if(!attempt(time,trial_,trialRate_,coefficient,trialResidual_,trialNorm_,&state)||
                   mpfr_cmp(trialNorm_.value,currentNorm_.value)>=0)continue;
                state.swap(trial_);
                rate.swap(trialRate_);
                residual_.swap(trialResidual_);
                mpfr_set_zero(currentNorm_.value,1);
                for(std::size_t k=0;k<n_;++k)
                    accumulateScaled(currentNorm_.value,residual_[k].value,state[k].value,known_[k].value);
                decreased=true;
                break;
            }
            if(!decreased) {
                history.diagnostic="No admissible damped step reduced the implicit endpoint residual.";
                return false;
            }
        }
        history.diagnostic="The implicit endpoint reached its Newton iteration limit.";
        return false;
    }

private:
    bool attempt(mpfr_srcptr time,const MpOdeVector& state,MpOdeVector& rate,
                 mpfr_srcptr coefficient,MpOdeVector& residual,MpFloat& norm,
                 const MpOdeVector* reference=nullptr) {
        try {
            const auto& scaleState=reference?*reference:state;
            for(const auto& value:state)validatePoint(value.value);
            field_.rate(time,state,rate);
            mpfr_set_zero(norm.value,1);
            for(std::size_t k=0;k<n_;++k) {
                mpfr_sub(residual[k].value,state[k].value,known_[k].value,rounding);
                mpfr_neg(tmp_.value,coefficient,rounding);
                mpfr_fma(residual[k].value,tmp_.value,rate[k].value,residual[k].value,rounding);
                validatePoint(residual[k].value);
                accumulateScaled(norm.value,residual[k].value,scaleState[k].value,known_[k].value);
            }
            return true;
        } catch(const Error& failure) {
            if(failure.status!=2)throw;
            return false;
        }
    }

    void accumulateScaled(mpfr_ptr norm,mpfr_srcptr value,mpfr_srcptr a,mpfr_srcptr b) {
        mpfr_abs(tmp_.value,a,rounding);
        mpfr_abs(scale_.value,b,rounding);
        mpfr_max(scale_.value,scale_.value,tmp_.value,rounding);
        mpfr_fma(scale_.value,scale_.value,rtol_,atol_,rounding);
        mpfr_abs(tmp_.value,value,rounding);
        mpfr_div(tmp_.value,tmp_.value,scale_.value,rounding);
        validatePoint(tmp_.value);
        mpfr_max(norm,norm,tmp_.value,rounding);
    }

    ScalarContext& context_;
    MpFractionalField& field_;
    std::size_t n_;
    unsigned bits_;
    mpfr_srcptr atol_,rtol_;
    std::size_t maximumNewton_,maximumHalvings_;
    MpLinearFactors factors_;
    MpOdeVector known_,trial_,trialRate_,residual_,trialResidual_,correction_;
    MpFloat currentNorm_,trialNorm_,scale_,tmp_,pivotTolerance_,factorScale_,roundoff_;
};

MpFractionalHistory computeMpFractionalHistory(ScalarContext& context,MpFractionalField& field,
     const MpOdeVector& grid,const MpOdeVector& initial,mpfr_srcptr alpha,mpfr_srcptr step,
     mpfr_srcptr atol,mpfr_srcptr rtol,unsigned bits,bool implicit,std::size_t maximumNewton,
     std::size_t maximumHalvings,const FractionalJson* previous=nullptr) {
    const auto n=initial.size(),nodes=grid.size();
    MpFractionalHistory history{{},{},{},"completed",{},0,0,0,bits};
    history.states.reserve(nodes*n);
    history.rates.reserve(nodes*n);
    history.times.reserve(nodes);
    auto state=mpOdeVector(n,bits),rate=mpOdeVector(n,bits);
    if(previous) {
        const auto& values=previous->at("states");
        const auto& rates=previous->at("rhs");
        if(!values.is_array()||!rates.is_array()||values.size()!=rates.size()||!values.size()||
           values.size()%n||values.size()/n>=nodes)
            throw Error(1,"Incomplete MPFR Caputo checkpoint history.");
        for(std::size_t j=0;j<values.size()/n;++j) {
            for(std::size_t k=0;k<n;++k) {
                context.tick(6);
                const auto x=context.parse(values[j*n+k].get<std::string>());
                const auto f=context.parse(rates[j*n+k].get<std::string>());
                if(x->kind!=Kind::point||f->kind!=Kind::point||x->bits!=bits||f->bits!=bits)
                    throw Error(1,"Checkpoint history is not in the required MPFR point precision.");
                auto point=readPoint(*x,bits),slope=readPoint(*f,bits);
                mpfr_set(state[k].value,point.value,rounding);
                mpfr_set(rate[k].value,slope.value,rounding);
                if(j==0&&!mpfr_equal_p(state[k].value,initial[k].value))
                    throw Error(1,"Checkpoint initial coordinates differ from the declared data.");
            }
            history.append(grid[j].value,state,rate);
        }
    } else {
        field.rate(grid.front().value,initial,rate);
        history.append(grid.front().value,initial,rate);
    }
    MpFractionalWeights weights(context,alpha,step,nodes-1,bits);
    MpFractionalStepper advance(context,field,n,bits,atol,rtol,maximumNewton,maximumHalvings);
    for(std::size_t j=history.times.size();j<nodes;++j) {
        try {
            if(!advance.step(history,weights,grid[j].value,state,rate,implicit)) {
                history.outcome="nonlinear_solve_failed";
                break;
            }
        } catch(const Error& failure) {
            if(failure.status!=2)throw;
            history.outcome=implicit?"nonlinear_solve_failed":"rhs_domain_failure";
            history.diagnostic=failure.what();
            break;
        }
        history.append(grid[j].value,state,rate);
        if(implicit)++history.discreteConvergences;
    }
    return history;
}

bool mpFractionalSameNode(mpfr_srcptr a,mpfr_srcptr b,mpfr_srcptr step,unsigned bits) {
    if(mpfr_equal_p(a,b))return true;
    MpFloat diff(bits),scale(bits),limit(bits),resolution(bits);
    mpfr_sub(diff.value,a,b,rounding);
    mpfr_abs(diff.value,diff.value,rounding);
    mpfr_abs(scale.value,a,rounding);
    mpfr_abs(limit.value,b,rounding);
    mpfr_max(scale.value,scale.value,limit.value,rounding);
    mpfr_mul_2si(limit.value,scale.value,4-static_cast<long>(bits),rounding);
    mpfr_div_2ui(resolution.value,step,16,rounding);
    mpfr_min(limit.value,limit.value,resolution.value,rounding);
    return mpfr_cmp(diff.value,limit.value)<=0;
}

std::string mpFractionalPoint(ScalarContext& context,mpfr_srcptr value,unsigned bits) {
    MpFloat narrowed(bits);
    mpfr_set(narrowed.value,value,rounding);
    return context.source(storePoint(context,narrowed.value));
}

void appendMpFractionalSamples(ScalarContext& context,MpFractionalField& field,
                    const MpFractionalHistory& history,const MpOdeVector& samples,
                    std::size_t n,mpfr_srcptr h,unsigned reportedBits,FractionalJson& result) {
    if(samples.empty())return;
    const auto bits=history.bits;
    auto state=mpOdeVector(n,bits),rate=mpOdeVector(n,bits);
    MpFloat theta(bits),value(bits),scale(bits);
    std::size_t left=0;
    std::size_t interpolated=0;
    for(const auto& sample:samples) {
        const auto t=sample.value;
        if(mpfr_cmp(t,history.times.back().value)>0&&!mpFractionalSameNode(t,history.times.back().value,h,bits))break;
        while(left+1<history.times.size()&&mpfr_cmp(t,history.times[left+1].value)>=0)++left;
        if(left+1<history.times.size()&&mpFractionalSameNode(t,history.times[left+1].value,h,bits))++left;
        context.tick(n*6);
        if(mpFractionalSameNode(t,history.times[left].value,h,bits)) {
            for(std::size_t k=0;k<n;++k) {
                mpfr_set(state[k].value,history.states[left*n+k].value,rounding);
                mpfr_set(rate[k].value,history.rates[left*n+k].value,rounding);
            }
        } else {
            if(left+1>=history.times.size()||mpfr_cmp(t,history.times[left].value)<0)
                throw Error(1,"MPFR Caputo output cannot be extrapolated.");
            mpfr_sub(theta.value,t,history.times[left].value,rounding);
            mpfr_sub(scale.value,history.times[left+1].value,history.times[left].value,rounding);
            mpfr_div(theta.value,theta.value,scale.value,rounding);
            for(std::size_t k=0;k<n;++k) {
                const auto base=history.states[left*n+k].value;
                mpfr_sub(value.value,history.states[(left+1)*n+k].value,base,rounding);
                mpfr_fma(state[k].value,theta.value,value.value,base,rounding);
            }
            field.rate(t,state,rate);
            ++interpolated;
        }
        result["times"].push_back(mpFractionalPoint(context,t,reportedBits));
        for(std::size_t k=0;k<n;++k) {
            result["entries"].push_back(mpFractionalPoint(context,state[k].value,reportedBits));
            result["rhs_values"].push_back(mpFractionalPoint(context,rate[k].value,reportedBits));
        }
    }
    result["interpolated_samples"]=interpolated;
}
} // namespace
#endif

nlohmann::json ScalarContext::integrateMpFractional(const nlohmann::json& request) {
#ifdef PENTA_HAVE_MPFR
    if(complex())throw Error(1,"Provide explicit real/imaginary coordinate equations to mpfdesolve.");
    if(request.value("abi",std::string{})!="penta_mp_caputo_v1")
        throw Error(1,"Unsupported MPFR fractional request version.");
    const auto digits=request.at("digits").get<unsigned>();
    const auto reportedBits=workingBits(digits), bits=reportedBits+mpFractionalGuardBits;
    const auto method=request.at("method").get<std::string>();
    const bool implicit=method=="pi_trapezoid";
    if(method!="pece"&&!implicit)throw Error(1,"Use pece or pi_trapezoid for fractional product integration.");
    const auto states=request.at("states").get<std::vector<std::string>>();
    const auto n=states.size();
    if(n<1||n>16||request.at("entries").size()!=n||request.at("initial").size()!=n)
        throw Error(1,"MPFR Caputo integration needs 1 to 16 matched real coordinates.");
    const auto& time=request.at("time").get_ref<const std::string&>();
    std::map<std::string,std::size_t> coordinates{{variable(time)->name,0}};
    for(std::size_t k=0;k<n;++k)
        if(!coordinates.emplace(variable(states[k])->name,k+1).second)
            throw Error(1,"MPFR Caputo clock and state names must be distinct.");
    const auto& parameterValues=request.at("parameters");
    if(!parameterValues.is_object()||parameterValues.size()>64)
        throw Error(1,"Use at most 64 closed real MPFR Caputo parameter bindings.");
    Substitutions parameters;
    for(const auto& [name,value]:parameterValues.items()) {
        auto expression=parse(value.get<std::string>());
        if(coordinates.contains(variable(name)->name)||!symbols(expression).empty())
            throw Error(1,"MPFR Caputo parameters must be closed and distinct from clock/state names.");
        parameters.emplace(name,std::move(expression));
    }
    const auto readList=[&](const FractionalJson& input,std::size_t maximum) {
        if(!input.is_array()||input.size()>maximum)
            throw Error(1,"Invalid MPFR Caputo coordinate or output array.");
        std::vector<Expr> entries;
        for(const auto& value:input)entries.push_back(parse(value.get<std::string>()));
        return entries;
    };
    const auto closedNumbers=[&](const std::vector<Expr>& input,unsigned precision) {
        if(std::ranges::any_of(input,[&](const auto& node){return !symbols(node).empty();}))
            throw Error(1,"MPFR Caputo numerical inputs must be closed real scalars.");
        auto result=mpOdeVector(input.size(),precision);
        if(!input.empty()) {
            MpOdeTape literals(*this,precision,input,{},{});
            literals.run({},result);
        }
        return result;
    };
    const auto equations=readList(request.at("entries"),n);
    const auto initialExpressions=readList(request.at("initial"),n);
    const auto initial=closedNumbers(initialExpressions,bits);
    const auto outputExpressions=readList(request.at("output_times"),2048);
    const auto requestedSamples=closedNumbers(outputExpressions,bits);
    const auto alphaExpression=parse(request.at("alpha").get<std::string>());
    const auto t0Expression=parse(request.at("t0").get<std::string>());
    const bool resuming=request.contains("history");
    const auto steps=request.at("steps").get<std::size_t>();
    const auto refinements=request.value("refinement",0u);
    const auto maximumNewton=request.value("max_newton",16u);
    const auto maximumHalvings=request.value("max_halvings",12u);
    const auto retain=request.value("retain_checkpoint",false);
    if(!steps||steps>mpFractionalMaximumSteps||refinements>2||
       steps>mpFractionalMaximumSteps/(1u<<refinements)||maximumNewton<1||maximumNewton>128||maximumHalvings>32)
        throw Error(1,"MPFR Caputo steps, refinement or Newton limits are outside the supported range.");
    if(resuming&&refinements)throw Error(1,"MPFR Caputo refinement re-integrates from the original initial state.");
    const auto t1Expression=!resuming?parse(request.at("t1").get<std::string>()):t0Expression;
    const auto input=closedNumbers({alphaExpression,t0Expression,t1Expression},bits);
    const auto alpha=input[0].value,t0=input[1].value,t1=input[2].value;
    const bool exactUnit=constant(alphaExpression,1)||
        (alphaExpression->kind==Kind::point&&mpfr_cmp_ui(readPoint(*alphaExpression,alphaExpression->bits).value,1)==0)||
        (alphaExpression->kind==Kind::approximate&&alphaExpression->approximation==1.);
    if(alphaExpression->kind==Kind::rational&&(alphaExpression->value<=0||alphaExpression->value>1))
        throw Error(1,"The common Caputo order must satisfy 0 < alpha <= 1.");
    if(mpfr_sgn(alpha)<=0||mpfr_cmp_ui(alpha,1)>0)
        throw Error(1,"The common Caputo order must satisfy 0 < alpha <= 1.");
    if(mpfr_cmp_ui(alpha,1)==0&&!exactUnit)
        throw Error(1,"The specified order rounds to one. Increase MPFR digits to preserve a nonunit Caputo order.");
    if(!resuming&&mpfr_cmp(t1,t0)<=0)
        throw Error(1,"The Caputo end time must strictly exceed its lower terminal at working precision.");
    auto samples=FractionalJson::array(), times=FractionalJson::array(), rates=FractionalJson::array();
    FractionalJson result{{"times",std::move(times)},{"entries",std::move(samples)},{"rhs_values",std::move(rates)},
        {"requested_method",method},{"digits",digits},{"bits",bits},{"operator","caputo"},{"backend","mpfr"},
        {"columns",n},{"alpha_point",source(storePoint(*this,alpha))},{"t0_point",mpFractionalPoint(*this,t0,reportedBits)},
        {"input_approximate",approximate()},{"interpolation","none"},{"interpolated_samples",0},
        {"history_work",0},{"nonlinear_iterations",0},{"nonlinear_convergences",0},
        {"refinement_grids",FractionalJson::array()},{"refinement_maxima",FractionalJson::array()},
        {"refinement_scaled_maxima",FractionalJson::array()},
        {"refinement_status",refinements?"pending":"not_requested"},{"history",nullptr},
        {"checkpoint_status",retain?"unavailable":"not_requested"}};
    const auto outputCount=requestedSamples.empty()?steps+1:requestedSamples.size();
    const auto estimate=(digits+112ULL);
    if(outputCount*n>4096||outputCount*(2*n+1)*estimate>2300000ULL)
        throw Error(7,"MPFR Caputo output exceeds its lossless array budget. Decimate the output times.");
    for(std::size_t k=1;k<requestedSamples.size();++k)
        if(mpfr_cmp(requestedSamples[k-1].value,requestedSamples[k].value)>=0)
            throw Error(1,"MPFR Caputo output times must increase strictly at working precision.");

    if(exactUnit) {
        if(resuming||refinements)throw Error(1,"Unit-order MPFR runs use the adaptive ordinary solver, with no fractional checkpoint or refinement.");
        auto ordinaryTimes=outputExpressions;
        auto start=std::size_t{0};
        if(requestedSamples.empty())ordinaryTimes={t0Expression,t1Expression};
        else {
            if(mpfr_cmp(requestedSamples.front().value,t0)<0||mpfr_cmp(requestedSamples.back().value,t1)>0)
                throw Error(1,"Unit-order output times must lie within the specified interval.");
            if(!mpfr_equal_p(requestedSamples.front().value,t0)) {
                ordinaryTimes.insert(ordinaryTimes.begin(),t0Expression);
                start=1;
            }
            if(!mpfr_equal_p(requestedSamples.back().value,t1))ordinaryTimes.push_back(t1Expression);
        }
        // Keep user-selected precision for time and state; numerical ordinary
        // error tolerances default to a practical number of digits.
        const auto defaultTolerance="1e-"+std::to_string(std::min(12u,std::max(1u,digits/2)));
        const auto atol=parse(request.value("atol",defaultTolerance)),rtol=parse(request.value("rtol",defaultTolerance));
        const auto tagged=integrateMpOde(equations,states,time,initialExpressions,ordinaryTimes,atol,rtol,
            parameters,digits,request.value("unit_max_steps",4096u),false,request.value("unit_method",std::string("radau")));
        const auto requestedRows=outputExpressions.empty()?std::size_t{2}:outputExpressions.size();
        const auto available=tagged.at("times").size();
        MpFractionalField field(*this,reportedBits,equations,states,coordinates,parameters,false);
        auto rate=mpOdeVector(n,reportedBits);
        for(std::size_t row=start;row<available&&row-start<requestedRows;++row) {
            result["times"].push_back(tagged["times"][row]);
            auto raw=std::vector<Expr>{parse(tagged["times"][row].get<std::string>())};
            for(std::size_t k=0;k<n;++k) {
                result["entries"].push_back(tagged["entries"][row*n+k]);
                raw.push_back(parse(tagged["entries"][row*n+k].get<std::string>()));
            }
            auto coordinatesAtSample=closedNumbers(raw,reportedBits);
            auto tick=std::move(coordinatesAtSample.front());
            auto state=mpOdeVector(n,reportedBits);
            for(std::size_t k=0;k<n;++k)mpfr_set(state[k].value,coordinatesAtSample[k+1].value,rounding);
            field.rate(tick.value,state,rate);
            for(const auto& value:rate)result["rhs_values"].push_back(source(storePoint(*this,value.value)));
        }
        result["actual_method"]=tagged["method"];
        result["backend"]="mpfr_ordinary_ode";
        result["operator"]="ordinary_derivative";
        result["status"]=tagged["execution"]=="completed"?"completed":tagged["outcome"].get<std::string>();
        result["diagnostic"]=tagged["diagnostic"];
        result["completed"]=tagged["execution"]=="completed";
        result["accepted_steps"]=tagged["accepted_steps"];
        result["field_evaluations"]=tagged["field_evaluations"].get<std::size_t>()+field.rateCalls;
        result["jacobian_evaluations"]=0;
        result["jacobian_source"]="ordinary_backend_internal";
        result["last_time"]=available?tagged["times"].back():result["t0_point"];
        result["step"]=nullptr;
        result["evidence"]=tagged["evidence"];
        result["rows"]=result["times"].size();
        result["checkpoint_status"]=retain?"unavailable_unit_order":"not_requested";
        return result;
    }

    if(request.contains("unit_method")||request.contains("unit_max_steps"))
        throw Error(1,"Ordinary unit-order settings require alpha=1.");
    const auto tolerance="1e-"+std::to_string(digits>6?digits-6:1);
    const auto tolerances=closedNumbers({parse(request.value("atol",tolerance)),parse(request.value("rtol",tolerance))},bits);
    const auto atol=tolerances[0].value,rtol=tolerances[1].value;
    if(mpfr_sgn(atol)<=0||mpfr_sgn(rtol)<0)
        throw Error(1,"MPFR Caputo tolerances need positive atol and nonnegative rtol.");
    auto preceding=std::size_t{0};
    MpFloat step(bits);
    const auto* previous=resuming?&request.at("history"):nullptr;
    if(resuming) {
        preceding=previous->at("accepted_steps").get<std::size_t>();
        if(!preceding||preceding>mpFractionalMaximumSteps-steps||
           previous->value("working_bits",0u)!=bits||previous->value("method",std::string{})!=method)
            throw Error(1,"The MPFR Caputo checkpoint has incompatible grid, algorithm or precision.");
        const auto rawStep=parse(previous->at("step").get<std::string>());
        if(rawStep->kind!=Kind::point||rawStep->bits!=bits)
            throw Error(1,"Invalid full-precision checkpoint grid step.");
        const auto saved=readPoint(*rawStep,bits);
        mpfr_set(step.value,saved.value,rounding);
        if(previous->at("states").size()!=(preceding+1)*n||previous->at("rhs").size()!=(preceding+1)*n)
            throw Error(1,"The MPFR Caputo checkpoint is missing accepted history.");
    } else {
        if(t1Expression->kind==Kind::rational&&t0Expression->kind==Kind::rational) {
            const auto exact=div(sub(t1Expression,t0Expression),integer(static_cast<int>(steps)));
            const auto h=closedNumbers({exact},bits);
            mpfr_set(step.value,h.front().value,rounding);
        } else {
            mpfr_sub(step.value,t1,t0,rounding);
            mpfr_div_ui(step.value,step.value,steps,rounding);
        }
    }
    validatePoint(step.value);
    if(mpfr_sgn(step.value)<=0)throw Error(1,"The MPFR Caputo uniform step must be positive.");
    const auto intervals=preceding+steps,largest=intervals*(1u<<refinements);
    if((largest+1)*n>mpFractionalMaximumCells||
       (retain&&(intervals+1)*n*2*estimate>1450000ULL))
        throw Error(7,"MPFR Caputo history or checkpoint exceeds its storage allowance.");
    const auto pairs=[](std::uint64_t count){return count*(count+1)/2;};
    auto terms=pairs(intervals)-pairs(preceding);
    for(unsigned level=1;level<=refinements;++level)terms+=pairs(intervals*(1u<<level));
    const auto estimatedWork=terms*n*4*(1+bits/128);
    if(request.contains("work_budget")&&estimatedWork>request.at("work_budget").get<std::uint64_t>())
        throw Error(7,"The full-history Caputo convolution alone exceeds the requested work allowance.");
    result["estimated_history_work"]=estimatedWork;
    const auto grid=fractionalGrid(*this,t0,step.value,intervals+1,bits);
    if(!requestedSamples.empty()) {
        const auto low=requestedSamples.front().value,high=requestedSamples.back().value;
        if((mpfr_cmp(low,t0)<0&&!mpFractionalSameNode(low,t0,step.value,bits))||
           (mpfr_cmp(high,grid.back().value)>0&&!mpFractionalSameNode(high,grid.back().value,step.value,bits)))
            throw Error(1,"MPFR Caputo output times must lie within the declared integration interval.");
    }
    MpFractionalField field(*this,bits,equations,states,coordinates,parameters,implicit);
    const auto base=computeMpFractionalHistory(*this,field,grid,initial,alpha,step.value,atol,rtol,
                     bits,implicit,maximumNewton,maximumHalvings,previous);
    const auto accepted=base.times.size()-1;
    MpOdeVector defaultSamples;
    if(requestedSamples.empty())
        for(std::size_t k=preceding;k<base.times.size();++k) {
            defaultSamples.emplace_back(bits);
            mpfr_set(defaultSamples.back().value,base.times[k].value,rounding);
        }
    appendMpFractionalSamples(*this,field,base,requestedSamples.empty()?defaultSamples:requestedSamples,n,step.value,reportedBits,result);
    result["status"]=base.outcome;
    result["completed"]=base.outcome=="completed";
    result["evidence"]=base.outcome!="completed"?"numerical_prefix":implicit?"discrete_nonlinear_convergence":"numerical_trajectory";
    result["diagnostic"]=base.diagnostic;
    result["accepted_steps"]=accepted;
    result["actual_method"]=method;
    result["last_time"]=mpFractionalPoint(*this,base.times.back().value,reportedBits);
    result["step"]=source(storePoint(*this,step.value));
    result["history_work"]=base.work;
    result["nonlinear_iterations"]=base.nonlinearIterations;
    result["nonlinear_convergences"]=base.discreteConvergences;
    result["jacobian_source"]=implicit?"symbolic":"not_used";
    result["interpolation"]="piecewise_linear";
    result["rows"]=result["times"].size();
    result["retained_cells"]=base.states.size()+base.rates.size();

    if(refinements) {
        result["refinement_grids"].push_back(intervals);
        result["refinement_status"]=base.outcome;
        const MpFractionalHistory* coarse=&base;
        std::optional<MpFractionalHistory> previousFine;
        MpFloat finerStep(bits),difference(bits),scale(bits),component(bits);
        auto maxima=mpOdeVector(n,bits), scaled=mpOdeVector(n,bits);
        for(unsigned j=1;j<=refinements&&result["refinement_status"]=="completed";++j) {
            const auto fineSize=intervals*(1u<<j);
            mpfr_div_2ui(finerStep.value,step.value,j,rounding);
            const auto fineGrid=fractionalGrid(*this,t0,finerStep.value,fineSize+1,bits);
            auto fine=computeMpFractionalHistory(*this,field,fineGrid,initial,alpha,finerStep.value,
                         atol,rtol,bits,implicit,maximumNewton,maximumHalvings);
            result["refinement_grids"].push_back(fineSize);
            result["history_work"]=result["history_work"].get<std::size_t>()+fine.work;
            result["nonlinear_iterations"]=result["nonlinear_iterations"].get<std::size_t>()+fine.nonlinearIterations;
            if(fine.outcome!="completed"){
                result["refinement_status"]=fine.outcome;
                break;
            }
            for(std::size_t k=0;k<n;++k) {
                mpfr_set_zero(maxima[k].value,1);
                mpfr_set_zero(scaled[k].value,1);
            }
            for(std::size_t row=0;row<coarse->times.size();++row) {
                tick(10*n*(1+bits/128));
                for(std::size_t k=0;k<n;++k) {
                    const mpfr_srcptr a=fine.states[2*row*n+k].value,b=coarse->states[row*n+k].value;
                    mpfr_sub(difference.value,a,b,rounding);
                    mpfr_abs(difference.value,difference.value,rounding);
                    mpfr_max(maxima[k].value,maxima[k].value,difference.value,rounding);
                    mpfr_abs(scale.value,a,rounding);
                    mpfr_abs(component.value,b,rounding);
                    mpfr_max(scale.value,scale.value,component.value,rounding);
                    if(mpfr_cmp_ui(scale.value,1)<0)mpfr_set_ui(scale.value,1,rounding);
                    mpfr_div(component.value,difference.value,scale.value,rounding);
                    mpfr_max(scaled[k].value,scaled[k].value,component.value,rounding);
                }
            }
            for(std::size_t k=0;k<n;++k) {
                result["refinement_maxima"].push_back(mpFractionalPoint(*this,maxima[k].value,reportedBits));
                result["refinement_scaled_maxima"].push_back(mpFractionalPoint(*this,scaled[k].value,reportedBits));
            }
            previousFine.emplace(std::move(fine));
            coarse=&*previousFine;
        }
    }
    result["field_evaluations"]=field.rateCalls;
    result["jacobian_evaluations"]=field.jacobianCalls;
    if(retain&&accepted) {
        auto history=FractionalJson{{"working_bits",bits},{"method",method},{"accepted_steps",accepted},
            {"step",result["step"]},{"states",FractionalJson::array()},{"rhs",FractionalJson::array()}};
        for(std::size_t k=0;k<base.states.size();++k) {
            tick(2);
            history["states"].push_back(source(storePoint(*this,base.states[k].value)));
            history["rhs"].push_back(source(storePoint(*this,base.rates[k].value)));
        }
        result["history"]=std::move(history);
        result["checkpoint_status"]="available";
    }
    return result;
#else
    (void)request;
    throw Error(4,"Multiprecision Caputo integration requires the optional MPFR backend.");
#endif
}
