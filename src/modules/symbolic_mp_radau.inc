// Included after the checked MPFR field and shared complete-pivot factorization.
class MpRadauStepper {
public:
    MpRadauStepper(ScalarContext& context,MpOdeField& field,std::size_t n,bool tangent,unsigned bits,unsigned count)
        : context_(context),field_(field),n_(n),width_(tangent?n+n*n:n),tangent_(tangent),bits_(bits),
          stages(count),
          stageStates_(mpOdeVector(stages*n,bits)),rates_(mpOdeVector(stages*n,bits)),
          jacobian_(mpOdeVector(stages*n*n,bits)),times_(mpOdeVector(stages,bits)),
          nodes_(mpOdeVector(stages,bits)),a_(mpOdeVector(stages*stages,bits)),
          scaledA_(mpOdeVector(stages*stages,bits)),residual_(mpOdeVector(stages*n,bits)),
          correction_(mpOdeVector(stages*n,bits)),fieldState_(mpOdeVector(n,bits)),
          fieldValues_(mpOdeVector(n+n*n,bits)),coarse_(mpOdeVector(width_,bits)),
          halfway_(mpOdeVector(width_,bits)),factor_(stages*n,bits),
          tangentRhs_(mpOdeVector(tangent?stages*n*n:0,bits)),
          tangentStages_(mpOdeVector(tangent?stages*n*n:0,bits)),
          scratch_(bits),peak_(bits),scale_(bits),roundoff_(bits),middle_(bits),increment_(bits),
          delta_(bits),zero_(bits),negative_(bits) {
        if(stages==3)initializeTableau();
        else initializeSeventhOrderTableau();
    }

    void attempt(mpfr_srcptr begin,mpfr_srcptr end,const MpOdeVector& state,
                 mpfr_srcptr atol,mpfr_srcptr rtol,MpOdeVector& candidate,mpfr_ptr error) {
        mpfr_sub(middle_.value,end,begin,rounding);
        mpfr_div_2ui(middle_.value,middle_.value,1,rounding);
        mpfr_add(middle_.value,begin,middle_.value,rounding);
        if(mpfr_equal_p(middle_.value,begin)||mpfr_equal_p(middle_.value,end))
            throw MpOdePrecisionLimit("MPFR Radau step doubling cannot distinguish its half-step time.");
        advance(begin,end,state,atol,rtol,coarse_);
        advance(begin,middle_.value,state,atol,rtol,halfway_);
        advance(middle_.value,end,halfway_,atol,rtol,candidate);
        mpfr_set_zero(error,1);
        for(std::size_t i=0;i<width_;++i) {
            componentScale(state[i].value,candidate[i].value,atol,rtol);
            mpfr_sub(delta_.value,candidate[i].value,coarse_[i].value,rounding);
            accumulateError(error,delta_.value);
        }
    }

    std::size_t newtonIterations=0;

private:
    void initializeTableau() {
        MpFloat sqrtSix(bits_);
        mpfr_sqrt_ui(sqrtSix.value,6,rounding);
        const auto entry=[&](MpFloat& output,long constant,long radical,unsigned denominator) {
            mpfr_mul_si(output.value,sqrtSix.value,radical,rounding);
            mpfr_add_si(output.value,output.value,constant,rounding);
            mpfr_div_ui(output.value,output.value,denominator,rounding);
        };
        entry(nodes_[0],4,-1,10);
        entry(nodes_[1],4,1,10);
        entry(nodes_[2],1,0,1);
        entry(a_[0],88,-7,360);
        entry(a_[1],296,-169,1800);
        entry(a_[2],-2,3,225);
        entry(a_[3],296,169,1800);
        entry(a_[4],88,7,360);
        entry(a_[5],-2,-3,225);
        entry(a_[6],16,-1,36);
        entry(a_[7],16,1,36);
        entry(a_[8],1,0,9);
    }

    void initializeSeventhOrderTableau() {
        // The interior right-Radau nodes on [0,1] are the three roots of
        // 35*c^3 - 45*c^2 + 15*c - 1. Each bracket is strictly monotone.
        constexpr std::array<unsigned,3> lowerNumerators{0,1,3};
        constexpr std::array<unsigned,3> lowerDenominators{1,4,4};
        constexpr std::array<unsigned,3> upperNumerators{1,1,9};
        constexpr std::array<unsigned,3> upperDenominators{5,2,10};
        const auto workBits=bits_+32;
        MpFloat lower(workBits),upper(workBits),middle(workBits),value(workBits);
        auto nodes=mpOdeVector(stages,workBits);
        for(unsigned j=0;j+1<stages;++j) {
            mpfr_set_ui(lower.value,lowerNumerators[j],rounding);
            mpfr_div_ui(lower.value,lower.value,lowerDenominators[j],rounding);
            mpfr_set_ui(upper.value,upperNumerators[j],rounding);
            mpfr_div_ui(upper.value,upper.value,upperDenominators[j],rounding);
            const int lowerSign=j==1?1:-1;
            for(unsigned step=0;step<=workBits;++step) {
                context_.tick(1+workBits/128);
                mpfr_add(middle.value,lower.value,upper.value,rounding);
                mpfr_div_2ui(middle.value,middle.value,1,rounding);
                if(mpfr_equal_p(middle.value,lower.value)||mpfr_equal_p(middle.value,upper.value))break;
                mpfr_mul_ui(value.value,middle.value,35,rounding);
                mpfr_sub_ui(value.value,value.value,45,rounding);
                mpfr_mul(value.value,value.value,middle.value,rounding);
                mpfr_add_ui(value.value,value.value,15,rounding);
                mpfr_mul(value.value,value.value,middle.value,rounding);
                mpfr_sub_ui(value.value,value.value,1,rounding);
                const int sign=mpfr_sgn(value.value);
                if(sign==0)break;
                mpfr_set(sign==lowerSign?lower.value:upper.value,middle.value,rounding);
            }
            mpfr_set(nodes[j].value,middle.value,rounding);
        }
        mpfr_set_ui(nodes.back().value,1,rounding);
        for(unsigned i=0;i<stages;++i)mpfr_set(nodes_[i].value,nodes[i].value,rounding);

        // Integrate the Lagrange basis polynomial at each node. The last
        // row gives the quadrature weights because the last node is 1.
        auto polynomial=mpOdeVector(stages,workBits);
        MpFloat denominator(workBits),delta(workBits),term(workBits);
        for(unsigned j=0;j<stages;++j) {
            for(auto& coefficient:polynomial)mpfr_set_zero(coefficient.value,1);
            mpfr_set_ui(polynomial[0].value,1,rounding);
            mpfr_set_ui(denominator.value,1,rounding);
            unsigned degree=0;
            for(unsigned k=0;k<stages;++k) {
                if(k==j)continue;
                const auto node=nodes[k].value;
                mpfr_sub(delta.value,nodes[j].value,node,rounding);
                mpfr_mul(denominator.value,denominator.value,delta.value,rounding);
                for(unsigned order=++degree;order>0;--order) {
                    mpfr_mul(term.value,node,polynomial[order].value,rounding);
                    mpfr_sub(polynomial[order].value,polynomial[order-1].value,term.value,rounding);
                }
                mpfr_mul(polynomial[0].value,polynomial[0].value,node,rounding);
                mpfr_neg(polynomial[0].value,polynomial[0].value,rounding);
            }
            for(unsigned i=0;i<stages;++i) {
                mpfr_set_zero(value.value,1);
                for(unsigned k=stages;k>0;--k) {
                    mpfr_div_ui(term.value,polynomial[k-1].value,k,rounding);
                    mpfr_fma(value.value,value.value,nodes[i].value,term.value,rounding);
                }
                mpfr_mul(value.value,value.value,nodes[i].value,rounding);
                mpfr_div(value.value,value.value,denominator.value,rounding);
                mpfr_set(a_[i*stages+j].value,value.value,rounding);
            }
        }
    }

    void componentScale(mpfr_srcptr initial,mpfr_srcptr final,mpfr_srcptr atol,mpfr_srcptr rtol) {
        mpfr_abs(peak_.value,initial,rounding);
        mpfr_abs(scratch_.value,final,rounding);
        mpfr_max(peak_.value,peak_.value,scratch_.value,rounding);
        mpfr_mul_2si(roundoff_.value,peak_.value,4-static_cast<long>(bits_),rounding);
        mpfr_fma(scale_.value,rtol,peak_.value,atol,rounding);
        if(mpfr_cmp(scale_.value,roundoff_.value)<0)
            throw MpOdePrecisionLimit("The error tolerance is below the working-precision roundoff scale.");
    }

    void accumulateError(mpfr_ptr error,mpfr_srcptr value) {
        mpfr_abs(scratch_.value,value,rounding);
        mpfr_div(scratch_.value,scratch_.value,scale_.value,rounding);
        validatePoint(scratch_.value);
        mpfr_max(error,error,scratch_.value,rounding);
    }

    void setStages(mpfr_srcptr begin,mpfr_srcptr end,const MpOdeVector& state) {
        mpfr_sub(increment_.value,end,begin,rounding);
        const int direction=mpfr_sgn(increment_.value);
        for(unsigned stage=0;stage<stages;++stage) {
            auto clock=times_[stage].value;
            if(stage+1==stages)mpfr_set(clock,end,rounding);
            else mpfr_fma(clock,nodes_[stage].value,increment_.value,begin,rounding);
            const auto previous=stage?times_[stage-1].value:begin;
            if(direction*mpfr_cmp(clock,previous)<=0)
                throw MpOdePrecisionLimit("MPFR Radau cannot distinguish its collocation stage times.");
            for(std::size_t row=0;row<n_;++row)
                mpfr_set(stageStates_[stage*n_+row].value,state[row].value,rounding);
        }
        for(std::size_t i=0;i<a_.size();++i)
            mpfr_mul(scaledA_[i].value,increment_.value,a_[i].value,rounding);
    }

    void evaluateStages() {
        for(unsigned stage=0;stage<stages;++stage) {
            const auto offset=stage*n_;
            for(std::size_t row=0;row<n_;++row)
                mpfr_set(fieldState_[row].value,stageStates_[offset+row].value,rounding);
            field_.evaluateLinearization(times_[stage].value,fieldState_,fieldValues_);
            for(std::size_t row=0;row<n_;++row)
                mpfr_set(rates_[offset+row].value,fieldValues_[row].value,rounding);
            for(std::size_t index=0;index<n_*n_;++index)
                mpfr_set(jacobian_[offset*n_+index].value,fieldValues_[n_+index].value,rounding);
        }
    }

    void factorStageSystem() {
        const auto order=stages*n_;
        context_.tick(order*order*(1+bits_/128));
        factor_.reset();
        for(unsigned i=0;i<stages;++i)
            for(unsigned j=0;j<stages;++j) {
                mpfr_neg(negative_.value,scaledA_[i*stages+j].value,rounding);
                for(std::size_t row=0;row<n_;++row)
                    for(std::size_t col=0;col<n_;++col) {
                        auto entry=factor_.values[(i*n_+row)*order+j*n_+col].value;
                        const auto deriv=jacobian_[(j*n_+row)*n_+col].value;
                        mpfr_mul(entry,negative_.value,deriv,rounding);
                        if(i==j&&row==col)mpfr_add_ui(entry,entry,1,rounding);
                        validatePoint(entry);
                    }
            }
        factor_.factor(context_,zero_.value);
        if(factor_.nonzeroPivots!=order)
            throw Error(2,"Radau Newton encountered a singular stage Jacobian.");
    }

    void newtonCorrection(const MpOdeVector& state) {
        for(unsigned stage=0;stage<stages;++stage)
            for(std::size_t row=0;row<n_;++row) {
                const auto index=stage*n_+row;
                auto value=residual_[index].value;
                mpfr_sub(value,state[row].value,stageStates_[index].value,rounding);
                for(unsigned j=0;j<stages;++j)
                    mpfr_fma(value,scaledA_[stage*stages+j].value,rates_[j*n_+row].value,value,rounding);
                validatePoint(value);
            }
        factor_.solve(context_,residual_,1,correction_);
    }

    void finish(const MpOdeVector& initial,MpOdeVector& output) {
        for(std::size_t row=0;row<n_;++row)
            mpfr_set(output[row].value,stageStates_[(stages-1)*n_+row].value,rounding);
        if(!tangent_)return;
        for(unsigned stage=0;stage<stages;++stage)
            for(std::size_t k=0;k<n_*n_;++k)
                mpfr_set(tangentRhs_[stage*n_*n_+k].value,initial[n_+k].value,rounding);
        factor_.solve(context_,tangentRhs_,n_,tangentStages_);
        for(std::size_t k=0;k<n_*n_;++k)
            mpfr_set(output[n_+k].value,tangentStages_[(stages-1)*n_*n_+k].value,rounding);
    }

    void advance(mpfr_srcptr begin,mpfr_srcptr end,const MpOdeVector& state,
                 mpfr_srcptr atol,mpfr_srcptr rtol,MpOdeVector& output) {
        setStages(begin,end,state);
        for(unsigned iteration=0;iteration<12;++iteration) {
            ++newtonIterations;
            evaluateStages();
            factorStageSystem();
            newtonCorrection(state);
            MpFloat error(bits_);
            for(std::size_t k=0;k<stageStates_.size();++k) {
                componentScale(state[k%n_].value,stageStates_[k].value,atol,rtol);
                accumulateError(error.value,correction_[k].value);
            }
            if(iteration&&mpfr_cmp_ui_2exp(error.value,1,-6)<=0) {
                finish(state,output);
                return;
            }
            for(std::size_t k=0;k<stageStates_.size();++k) {
                auto value=stageStates_[k].value;
                mpfr_add(value,value,correction_[k].value,rounding);
                validatePoint(value);
            }
        }
        throw Error(2,"Radau Newton did not converge within 12 iterations.");
    }

    ScalarContext& context_;
    MpOdeField& field_;
    std::size_t n_,width_;
    bool tangent_;
    unsigned bits_;
    const unsigned stages;
    MpOdeVector stageStates_,rates_,jacobian_,times_,nodes_,a_,scaledA_,residual_,correction_;
    MpOdeVector fieldState_,fieldValues_,coarse_,halfway_;
    MpLinearFactors factor_;
    MpOdeVector tangentRhs_,tangentStages_;
    MpFloat scratch_,peak_,scale_,roundoff_,middle_,increment_,delta_,zero_,negative_;
};


