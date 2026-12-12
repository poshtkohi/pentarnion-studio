// Included after the symbolic DAG and MPFR scalar implementation.
#ifdef PENTA_HAVE_MPFR
namespace {
using MpOdeJson = nlohmann::json;
using MpOdeVector = std::vector<MpFloat>;

MpOdeVector mpOdeVector(std::size_t count,unsigned bits) {
    MpOdeVector values;
    values.reserve(count);
    for(std::size_t i=0;i<count;++i)values.emplace_back(bits);
    return values;
}

void copyMpOdeVector(MpOdeVector& destination,const MpOdeVector& source) {
    for(std::size_t i=0;i<destination.size();++i)
        mpfr_set(destination[i].value,source[i].value,rounding);
}

// Resolve dependency order once, convert constants once, and bind live stage
// values by slot. The time stepper never reconstructs or interns expression nodes.
#include "symbolic_mp_linear_factors.inc"

class MpOdeTape {
public:
    MpOdeTape(ScalarContext& context,unsigned bits,const std::vector<Expr>& outputs,
              const std::map<std::string,std::size_t>& inputs,const Substitutions& parameters,
              const std::vector<Condition>& guards={})
        : context_(context),bits_(bits) {
        for(const auto& expression:outputs)outputs_.push_back(lower(expression,inputs,parameters));
        for(const auto& condition:guards)
            guards_.push_back({condition.relation,lower(condition.expression,inputs,parameters)});
    }

    void run(const MpOdeVector& binding,MpOdeVector& output) {
        context_.tick(program_.size()*(1+bits_/128));
        for(std::size_t i=0;i<program_.size();++i) {
            const auto& ins=program_[i];
            const auto& node=*ins.node;
            const auto target=storage_[i].value;
            const auto arg=[&](std::size_t j){return storage_[ins.operands[j]].value;};
            switch(node.kind) {
            case Kind::rational:
            case Kind::approximate:
            case Kind::point:
            case Kind::pi:
                continue;
            case Kind::imaginary:
                throw Error(1,"MPFR integration requires a real coordinate field.");
            case Kind::variable:
                if(ins.input!=noInput)mpfr_set(target,binding[ins.input].value,rounding);
                else mpfr_set(target,arg(0),rounding);
                break;
            case Kind::sum:
                mpfr_set_zero(target,1);
                for(const auto child:ins.operands)mpfr_add(target,target,storage_[child].value,rounding);
                break;
            case Kind::product:
                mpfr_set_ui(target,1,rounding);
                for(const auto child:ins.operands)mpfr_mul(target,target,storage_[child].value,rounding);
                break;
            case Kind::power:
                mpfr_pow_si(target,arg(0),node.exponent,rounding);
                break;
            case Kind::function:
                mpfr_set_zero(target,1);
                pointFunction(node.name,target,arg(0),ins.operands.size()==2?arg(1):nullptr);
                break;
            }
            validatePoint(target);
        }
        for(const auto& [relation,index]:guards_) {
            const auto sign=mpfr_sgn(storage_[index].value);
            const bool valid=relation=="nonzero"?sign!=0:relation=="nonnegative"?sign>=0:sign>0;
            if(!valid)throw Error(2,"MPFR ODE stage failed a symbolic domain condition.");
        }
        for(std::size_t i=0;i<outputs_.size();++i)mpfr_set(output[i].value,storage_[outputs_[i]].value,rounding);
    }

private:
    static constexpr auto noInput=std::numeric_limits<std::size_t>::max();
    struct Instruction {
        Expr node;
        std::vector<std::size_t> operands;
        std::size_t input=noInput;
    };

    std::size_t lower(const Expr& node,const std::map<std::string,std::size_t>& inputs,
                      const Substitutions& parameters) {
        if(const auto found=lowered_.find(node.get());found!=lowered_.end())return found->second;
        context_.tick();
        if(program_.size()>=16384)throw Error(7,"The MPFR field exceeds its expression instruction budget.");
        Instruction ins{node,{},noInput};
        if(node->kind==Kind::variable) {
            if(const auto found=inputs.find(node->name);found!=inputs.end())ins.input=found->second;
            else if(const auto bound=parameters.find(node->name);bound!=parameters.end())
                ins.operands.push_back(lower(bound->second,inputs,parameters));
            else throw Error(1,"MPFR ODE variable is not a state, clock or bound parameter: "+node->name);
        } else {
            for(const auto& child:node->children)ins.operands.push_back(lower(child,inputs,parameters));
        }
        const auto index=program_.size();
        storage_.emplace_back(bits_);
        auto target=storage_.back().value;
        switch(node->kind) {
        case Kind::rational: {
            const MpRational exact(node->value);
            mpfr_set_q(target,exact.value,rounding);
            break;
        }
        case Kind::approximate: mpfr_set_d(target,node->approximation,rounding); break;
        case Kind::point: {
            const auto value=readPoint(*node,bits_);
            mpfr_set(target,value.value,rounding);
            break;
        }
        case Kind::pi: mpfr_const_pi(target,rounding); break;
        default: break;
        }
        validatePoint(target);
        lowered_.emplace(node.get(),index);
        program_.push_back(std::move(ins));
        return index;
    }

    ScalarContext& context_;
    unsigned bits_;
    std::unordered_map<const Node*,std::size_t> lowered_;
    std::vector<Instruction> program_;
    MpOdeVector storage_;
    std::vector<std::size_t> outputs_;
    std::vector<std::pair<std::string,std::size_t>> guards_;
};

// Factor a constant matrix once or a clock-dependent matrix at each stage time.
// State-independent mass reduction uses the same factors for the rates and
// analytic state Jacobian.
class MpOdeMass {
public:
    MpOdeMass(ScalarContext& context,const Matrix& mass,std::size_t width,unsigned bits,
              std::size_t fieldColumns,const std::string& clock)
        : context_(context),width_(width),columns_(fieldColumns),bits_(bits),guardBits_(bits+48),
          factors_(width,bits),rounded_(mpOdeVector(width*width,bits)),
          input_(mpOdeVector(width*width,guardBits_)),identity_(mpOdeVector(width*width,bits)),
          inverse_(mpOdeVector(width*width,bits)),rhs_(mpOdeVector(width*fieldColumns,bits)),
          solved_(mpOdeVector(width*fieldColumns,bits)),lastTime_(bits),
          reciprocalCondition_(guardBits_) {
        if(mass.size()!=width||std::ranges::any_of(mass,[width](const auto& row){return row.size()!=width;}))
            throw Error(1,"The MPFR ODE mass matrix must be square in the ordered state coordinates.");
        const auto clockOnly=[&](const Expr& entry) {
            const auto symbols=context.symbols(entry);
            return symbols.empty()||(symbols.size()==1&&symbols.contains(clock));
        };
        std::vector<Expr> entries;
        entries.reserve(width*width);
        for(const auto& row:mass)
            for(const auto& entry:row) {
                if(!clockOnly(entry))
                    throw Error(1,"MPFR ODE mass entries may depend only on the clock.");
                timeDependent_=timeDependent_||!context.symbols(entry).empty();
                entries.push_back(entry);
            }

        const std::map<std::string,std::size_t> clocks=timeDependent_?
            std::map<std::string,std::size_t>{{clock,0}}:std::map<std::string,std::size_t>{};
        std::vector<Condition> massGuards;
        for(const auto& guard:context.conditions())
            if(timeDependent_?clockOnly(guard.expression):context.symbols(guard.expression).empty())
                massGuards.push_back(guard);
        workTape_.emplace(context,bits_,entries,clocks,Substitutions{},massGuards);
        guardTape_.emplace(context,guardBits_,entries,clocks,Substitutions{},massGuards);
        for(std::size_t i=0;i<width_;++i)mpfr_set_ui(identity_[i*width_+i].value,1,rounding);
        if(timeDependent_) {
            workClock_=mpOdeVector(1,bits_);
            guardClock_=mpOdeVector(1,guardBits_);
        } else prepare(nullptr);
    }

    void apply(mpfr_srcptr time,MpOdeVector& values) {
        if(timeDependent_&&(!prepared_||!mpfr_equal_p(time,lastTime_.value)))prepare(time);
        for(std::size_t row=0;row<width_;++row) {
            mpfr_set(rhs_[row*columns_].value,values[row].value,rounding);
            for(std::size_t column=1;column<columns_;++column)
                mpfr_set(rhs_[row*columns_+column].value,
                         values[width_+row*width_+column-1].value,rounding);
        }
        factors_.solve(context_,rhs_,columns_,solved_);
        for(std::size_t row=0;row<width_;++row) {
            mpfr_set(values[row].value,solved_[row*columns_].value,rounding);
            for(std::size_t column=1;column<columns_;++column)
                mpfr_set(values[width_+row*width_+column-1].value,
                         solved_[row*columns_+column].value,rounding);
        }
    }

    bool timeDependent() const { return timeDependent_; }
    mpfr_srcptr reciprocalCondition() const { return reciprocalCondition_.value; }

private:
    void prepare(mpfr_srcptr time) {
        prepared_=false;
        if(timeDependent_) {
            mpfr_set(workClock_.front().value,time,rounding);
            mpfr_set(guardClock_.front().value,time,rounding);
        }
        workTape_->run(workClock_,rounded_);
        guardTape_->run(guardClock_,input_);
        MpFloat scale(guardBits_),threshold(guardBits_),roundoff(guardBits_);
        mpMatrixNorm(scale.value,rounded_,width_,width_);
        mpLinearRankThreshold(threshold.value,roundoff.value,scale.value,bits_,width_);
        copyMpOdeVector(factors_.values,rounded_);
        factors_.reset();
        factors_.factor(context_,threshold.value);
        if(factors_.numericalRank!=width_)
            throw Error(2,"The ODE mass matrix is singular or unresolved at working precision.");

        factors_.solve(context_,identity_,width_,inverse_);
        MpFloat inputNorm(guardBits_),inverseNorm(guardBits_),condition(guardBits_),defect(guardBits_);
        mpMatrixNorm(inputNorm.value,input_,width_,width_);
        mpMatrixNorm(inverseNorm.value,inverse_,width_,width_);
        mpLinearDefect(context_,defect.value,input_,inverse_,identity_,width_,width_);
        mpfr_mul(condition.value,inputNorm.value,inverseNorm.value,rounding);
        validatePoint(condition.value);
        mpfr_mul(threshold.value,condition.value,roundoff.value,rounding);
        if(mpfr_cmp_ui_2exp(threshold.value,1,-8)>=0||mpfr_cmp_ui_2exp(defect.value,1,-4)>=0)
            throw Error(2,"The ODE mass matrix is too ill-conditioned at working precision.");
        mpfr_ui_div(condition.value,1,condition.value,rounding);
        if(!hasCondition_||mpfr_less_p(condition.value,reciprocalCondition_.value))
            mpfr_set(reciprocalCondition_.value,condition.value,rounding);
        hasCondition_=true;
        if(timeDependent_)mpfr_set(lastTime_.value,time,rounding);
        prepared_=true;
    }

    ScalarContext& context_;
    std::size_t width_,columns_;
    unsigned bits_,guardBits_;
    MpLinearFactors factors_;
    MpOdeVector rounded_,input_,identity_,inverse_,rhs_,solved_,workClock_,guardClock_;
    MpFloat lastTime_,reciprocalCondition_;
    std::optional<MpOdeTape> workTape_,guardTape_;
    bool timeDependent_=false,prepared_=false,hasCondition_=false;
};

class MpOdeField {
public:
    MpOdeField(ScalarContext& context,unsigned bits,std::size_t width,bool tangent,
               const std::vector<Expr>& expressions,const std::map<std::string,std::size_t>& inputs,
               const Substitutions& parameters,MpOdeMass* mass)
        : context_(context),width_(width),tangent_(tangent),mass_(mass),
          tape_(context,bits,expressions,inputs,parameters,context.conditions()),
          bindings_(mpOdeVector(1+width,bits)),values_(mpOdeVector(expressions.size(),bits)),
          product_(bits) {}

    void evaluateLinearization(mpfr_srcptr time,const MpOdeVector& y,MpOdeVector& values) {
        evaluateTape(time,y);
        copyMpOdeVector(values,values_);
    }

    void evaluate(mpfr_srcptr time,const MpOdeVector& y,MpOdeVector& rates) {
        evaluateTape(time,y);
        for(std::size_t i=0;i<width_;++i)mpfr_set(rates[i].value,values_[i].value,rounding);
        if(!tangent_)return;
        context_.tick(width_*width_*width_);
        for(std::size_t row=0;row<width_;++row) {
            for(std::size_t col=0;col<width_;++col) {
                auto output=rates[width_+row*width_+col].value;
                mpfr_set_zero(output,1);
                for(std::size_t k=0;k<width_;++k) {
                    mpfr_mul(product_.value,values_[width_+row*width_+k].value,
                             y[width_+k*width_+col].value,rounding);
                    mpfr_add(output,output,product_.value,rounding);
                }
                validatePoint(output);
            }
        }
    }

    std::size_t evaluations=0;

private:
    void evaluateTape(mpfr_srcptr time,const MpOdeVector& y) {
        ++evaluations;
        mpfr_set(bindings_[0].value,time,rounding);
        for(std::size_t i=0;i<width_;++i)mpfr_set(bindings_[i+1].value,y[i].value,rounding);
        tape_.run(bindings_,values_);
        if(mass_)mass_->apply(time,values_);
    }

    ScalarContext& context_;
    std::size_t width_;
    bool tangent_;
    MpOdeMass* mass_;
    MpOdeTape tape_;
    MpOdeVector bindings_,values_;
    MpFloat product_;
};

struct MpOdePrecisionLimit : std::runtime_error {
    using std::runtime_error::runtime_error;
};

#include "symbolic_mp_radau.inc"

// Polynomial Richardson extrapolation of the Gragg-smoothed modified
// midpoint rule with 2,4,...,16 subdivisions. The diagonal has order 16.
// The final row's penultimate column has order 14 and estimates local error.
class MpMidpointExtrapolator {
public:
    static constexpr unsigned levels=8;
    static constexpr unsigned errorPower=2*levels-1;

    MpMidpointExtrapolator(MpOdeField& field,std::size_t width,unsigned bits)
        : field_(field),width_(width),bits_(bits),
          past_(mpOdeVector(width,bits)),present_(mpOdeVector(width,bits)),next_(mpOdeVector(width,bits)),
          rates_(mpOdeVector(width,bits)),beginningRates_(mpOdeVector(width,bits)),increment_(bits),doubleIncrement_(bits),stageTime_(bits),
          squareNow_(bits),squarePrevious_(bits),scratch_(bits),scale_(bits),difference_(bits) {
        for(unsigned i=0;i<levels;++i) {
            previous_.push_back(mpOdeVector(width,bits));
            current_.push_back(mpOdeVector(width,bits));
        }
    }

    void attempt(mpfr_srcptr begin,mpfr_srcptr end,mpfr_srcptr step,const MpOdeVector& y,
                 mpfr_srcptr atol,mpfr_srcptr rtol,MpOdeVector& candidate,mpfr_ptr error) {
        field_.evaluate(begin,y,rates_);
        copyMpOdeVector(beginningRates_,rates_);
        for(unsigned i=0;i<levels;++i) {
            const unsigned subdivisions=2*(i+1);
            midpoint(begin,end,step,y,subdivisions,current_[0]);
            for(unsigned order=1;order<=i;++order) {
                const unsigned prior=2*(i+1-order);
                const unsigned difference=subdivisions*subdivisions-prior*prior;
                mpfr_set_ui(squarePrevious_.value,prior*prior,rounding);
                mpfr_set_ui(squareNow_.value,difference,rounding);
                for(std::size_t component=0;component<width_;++component) {
                    const auto base=current_[order-1][component].value;
                    mpfr_sub(scratch_.value,base,previous_[order-1][component].value,rounding);
                    mpfr_mul(scratch_.value,scratch_.value,squarePrevious_.value,rounding);
                    mpfr_div(scratch_.value,scratch_.value,squareNow_.value,rounding);
                    mpfr_add(current_[order][component].value,base,scratch_.value,rounding);
                }
            }
            current_.swap(previous_);
        }
        copyMpOdeVector(candidate,previous_[levels-1]);
        mpfr_set_zero(error,1);
        for(std::size_t i=0;i<width_;++i) {
            validatePoint(candidate[i].value);
            mpfr_abs(scale_.value,y[i].value,rounding);
            mpfr_abs(scratch_.value,candidate[i].value,rounding);
            mpfr_max(scale_.value,scale_.value,scratch_.value,rounding);
            mpfr_mul_2si(scratch_.value,scale_.value,4-static_cast<long>(bits_),rounding);
            mpfr_fma(scale_.value,rtol,scale_.value,atol,rounding);
            if(mpfr_cmp(scale_.value,scratch_.value)<0)
                throw MpOdePrecisionLimit("The error tolerance is below the working-precision roundoff scale.");
            mpfr_sub(difference_.value,candidate[i].value,previous_[levels-2][i].value,rounding);
            mpfr_abs(difference_.value,difference_.value,rounding);
            mpfr_div(difference_.value,difference_.value,scale_.value,rounding);
            validatePoint(difference_.value);
            mpfr_max(error,error,difference_.value,rounding);
        }
        if(mpfr_cmp_ui(error,1)<=0)field_.evaluate(end,candidate,rates_);
    }

private:
    void midpoint(mpfr_srcptr begin,mpfr_srcptr end,mpfr_srcptr step,const MpOdeVector& y,
                  unsigned subdivisions,MpOdeVector& output) {
        mpfr_div_ui(increment_.value,step,subdivisions,rounding);
        mpfr_mul_2ui(doubleIncrement_.value,increment_.value,1,rounding);
        if(mpfr_zero_p(increment_.value))throw MpOdePrecisionLimit("MPFR midpoint subdivision cannot advance time.");
        copyMpOdeVector(past_,y);
        for(std::size_t k=0;k<width_;++k)
            mpfr_fma(present_[k].value,increment_.value,beginningRates_[k].value,y[k].value,rounding);
        for(unsigned j=1;j<subdivisions;++j) {
            mpfr_mul_ui(stageTime_.value,increment_.value,j,rounding);
            mpfr_add(stageTime_.value,begin,stageTime_.value,rounding);
            if(mpfr_equal_p(stageTime_.value,begin)||mpfr_equal_p(stageTime_.value,end))
                throw MpOdePrecisionLimit("MPFR midpoint subdivision cannot distinguish its stage times.");
            field_.evaluate(stageTime_.value,present_,rates_);
            for(std::size_t k=0;k<width_;++k)
                mpfr_fma(next_[k].value,doubleIncrement_.value,rates_[k].value,past_[k].value,rounding);
            past_.swap(present_);
            present_.swap(next_);
        }
        field_.evaluate(end,present_,rates_);
        for(std::size_t k=0;k<width_;++k) {
            mpfr_add(scratch_.value,past_[k].value,present_[k].value,rounding);
            mpfr_fma(scratch_.value,increment_.value,rates_[k].value,scratch_.value,rounding);
            mpfr_div_2ui(output[k].value,scratch_.value,1,rounding);
        }
    }

    MpOdeField& field_;
    std::size_t width_;
    unsigned bits_;
    MpOdeVector past_,present_,next_,rates_,beginningRates_;
    MpFloat increment_,doubleIncrement_,stageTime_,squareNow_,squarePrevious_,scratch_,scale_,difference_;
    std::vector<MpOdeVector> previous_,current_;
};

// QR restarts normalize the evolving tangent basis at the requested samples.
// Keep the triangular factors separately so the cumulative fundamental
// matrix remains available alongside finite-time QR growth estimates.
class MpOdeTangent {
public:
    MpOdeTangent(std::size_t width,unsigned bits)
        : width_(width),r_(mpOdeVector(width*width,bits)),accumulated_(mpOdeVector(width*width,bits)),
          product_(mpOdeVector(width*width,bits)),logarithms_(mpOdeVector(width,bits)),
          column_(mpOdeVector(width,bits)),projection_(bits),term_(bits),value_(bits) {
        for(std::size_t i=0;i<width;++i)mpfr_set_ui(accumulated_[i*width+i].value,1,rounding);
    }

    MpOdeJson record(ScalarContext& context,MpOdeVector& y) {
        context.tick(5*width_*width_*width_);
        const auto q=[&](std::size_t row,std::size_t col){return y[width_+row*width_+col].value;};
        for(auto& item:r_)mpfr_set_zero(item.value,1);
        for(std::size_t col=0;col<width_;++col) {
            for(std::size_t row=0;row<width_;++row)
                mpfr_set(column_[row].value,q(row,col),rounding);
            for(unsigned pass=0;pass<2;++pass) {
                for(std::size_t j=0;j<col;++j) {
                    mpfr_set_zero(projection_.value,1);
                    for(std::size_t row=0;row<width_;++row)
                        addProduct(projection_.value,q(row,j),column_[row].value);
                    auto coefficient=r_[j*width_+col].value;
                    mpfr_add(coefficient,coefficient,projection_.value,rounding);
                    for(std::size_t row=0;row<width_;++row) {
                        mpfr_mul(term_.value,projection_.value,q(row,j),rounding);
                        mpfr_sub(column_[row].value,column_[row].value,term_.value,rounding);
                    }
                }
            }
            auto norm=r_[col*width_+col].value;
            for(std::size_t row=0;row<width_;++row)
                mpfr_hypot(norm,norm,column_[row].value,rounding);
            validatePoint(norm);
            if(mpfr_zero_p(norm))throw Error(2,"The MPFR tangent basis lost numerical rank before QR normalization.");
            mpfr_log(value_.value,norm,rounding);
            mpfr_add(logarithms_[col].value,logarithms_[col].value,value_.value,rounding);
            for(std::size_t row=0;row<width_;++row)
                mpfr_div(q(row,col),column_[row].value,norm,rounding);
        }

        for(std::size_t row=0;row<width_;++row) {
            for(std::size_t col=row;col<width_;++col) {
                auto output=product_[row*width_+col].value;
                mpfr_set_zero(output,1);
                for(std::size_t k=row;k<=col;++k)
                    addProduct(output,r_[row*width_+k].value,accumulated_[k*width_+col].value);
            }
        }
        accumulated_.swap(product_);
        auto result=MpOdeJson::array();
        for(std::size_t row=0;row<width_;++row) {
            for(std::size_t col=0;col<width_;++col) {
                mpfr_set_zero(value_.value,1);
                for(std::size_t k=0;k<=col;++k)
                    addProduct(value_.value,q(row,k),accumulated_[k*width_+col].value);
                result.push_back(context.source(storePoint(context,value_.value)));
            }
        }
        return result;
    }

    MpOdeJson growth(ScalarContext& context,mpfr_srcptr duration) {
        auto result=MpOdeJson::array();
        for(std::size_t i=0;i<width_;++i) {
            mpfr_div(value_.value,logarithms_[i].value,duration,rounding);
            result.push_back(context.source(storePoint(context,value_.value)));
        }
        return result;
    }

private:
    void addProduct(mpfr_ptr target,mpfr_srcptr left,mpfr_srcptr right) {
        mpfr_fma(target,left,right,target,rounding);
    }

    std::size_t width_;
    MpOdeVector r_,accumulated_,product_,logarithms_,column_;
    MpFloat projection_,term_,value_;
};

void updateMpOdeStep(mpfr_ptr step,mpfr_srcptr error,unsigned bits,unsigned errorPower) {
    MpFloat factor(bits);
    if(mpfr_zero_p(error))mpfr_set_ui(factor.value,4,rounding);
    else {
        mpfr_rootn_ui(factor.value,error,errorPower,rounding);
        mpfr_ui_div(factor.value,9,factor.value,rounding);
        mpfr_div_ui(factor.value,factor.value,10,rounding);
        if(mpfr_cmp_ui_2exp(factor.value,1,-2)<0)mpfr_set_ui_2exp(factor.value,1,-2,rounding);
        if(mpfr_cmp_ui(factor.value,4)>0)mpfr_set_ui(factor.value,4,rounding);
    }
    mpfr_mul(step,step,factor.value,rounding);
}

} // namespace
#endif

nlohmann::json ScalarContext::integrateMpOde(const std::vector<Expr>& rhs,
    const std::vector<std::string>& states,std::string_view time,
    const std::vector<Expr>& initial,const std::vector<Expr>& sampleTimes,
    const Expr& absoluteTolerance,const Expr& relativeTolerance,
    const Substitutions& parameters,unsigned digits,std::size_t maximumSteps,bool tangent,std::string_view method,const Matrix& mass) {
#ifdef PENTA_HAVE_MPFR
    if(complex())throw Error(1,"Use real coordinate equations with the MPFR integrator.");
    if(method!="midpoint"&&method!="radau"&&method!="radau7")
        throw Error(1,"Choose midpoint, radau or radau7 for MPFR ODE integration.");
    const bool stiff=method!="midpoint";
    const unsigned radauStages=method=="radau7"?4:3;
    const auto n=states.size();
    const auto bits=workingBits(digits);
    const auto width=tangent?n+n*n:n;
    if(n==0||n>16||rhs.size()!=n||initial.size()!=n)
        throw Error(1,"MPFR integration requires 1 to 16 matching real states, equations and initial values.");
    if(sampleTimes.size()<2||sampleTimes.size()>2048||maximumSteps<1||maximumSteps>100000)
        throw Error(1,"MPFR integration requires 2 to 2048 sample times and 1 to 100000 attempted steps.");
    if(sampleTimes.size()*n>4096 || (tangent && sampleTimes.size()*n*n>4096) ||
       sampleTimes.size()*(1+width)*(digits+64)>2600000)
        throw Error(7,"The requested MPFR trajectory exceeds its lossless output budget.");

    std::map<std::string,std::size_t> coordinates;
    coordinates.emplace(variable(time)->name,0);
    for(std::size_t i=0;i<n;++i)
        if(!coordinates.emplace(variable(states[i])->name,i+1).second)
            throw Error(1,"MPFR ODE state and clock names must be distinct.");
    for(const auto& [id,param]:parameters) {
        variable(id);
        if(coordinates.contains(id)||!symbols(param).empty())
            throw Error(1,"An MPFR parameter must be a distinct name bound to a closed real scalar.");
    }
    std::vector<Expr> closed=initial;
    closed.insert(closed.end(),sampleTimes.begin(),sampleTimes.end());
    closed.push_back(absoluteTolerance);
    closed.push_back(relativeTolerance);
    if(std::any_of(closed.begin(),closed.end(),[&](const auto& expr){return !symbols(expr).empty();}))
        throw Error(1,"Initial values, sample times and tolerances must be closed real scalars.");

    MpOdeVector numbers=mpOdeVector(closed.size(),bits);
    MpOdeTape literals(*this,bits,closed,{},{});
    literals.run({},numbers);
    const auto atol=numbers[n+sampleTimes.size()].value;
    const auto rtol=numbers[n+sampleTimes.size()+1].value;
    if(mpfr_sgn(atol)<=0||mpfr_sgn(rtol)<0)
        throw Error(1,"MPFR ODE tolerances require positive atol and nonnegative rtol.");
    const int direction=mpfr_cmp(numbers[n+1].value,numbers[n].value)>0?1:-1;
    for(std::size_t i=1;i<sampleTimes.size();++i)
        if(direction*mpfr_cmp(numbers[n+i].value,numbers[n+i-1].value)<=0)
            throw Error(1,"MPFR sample times must be strictly monotone at working precision.");

    auto equations=rhs;
    if(tangent||stiff) {
        for(const auto& equation:rhs)
            for(const auto& id:states)equations.push_back(diff(equation,id));
    }
    std::optional<MpOdeMass> massOperator;
    if(!mass.empty())massOperator.emplace(*this,mass,n,bits,(tangent||stiff)?1+n:1,variable(time)->name);
    MpOdeField field(*this,bits,n,tangent,equations,coordinates,parameters,
                     massOperator?&*massOperator:nullptr);
    std::optional<MpMidpointExtrapolator> midpoint;
    std::optional<MpRadauStepper> radau;
    if(stiff)radau.emplace(*this,field,n,tangent,bits,radauStages);
    else midpoint.emplace(field,width,bits);
    const auto errorPower=stiff?2*radauStages:MpMidpointExtrapolator::errorPower;
    auto y=mpOdeVector(width,bits);
    auto candidate=mpOdeVector(width,bits);
    for(std::size_t i=0;i<n;++i) {
        mpfr_set(y[i].value,numbers[i].value,rounding);
        if(tangent)mpfr_set_ui(y[n+i*n+i].value,1,rounding);
    }
    MpFloat currentTime(bits),end(bits),remaining(bits),step(bits),error(bits),maxError(bits),duration(bits);
    mpfr_set(currentTime.value,numbers[n].value,rounding);
    mpfr_sub(step.value,numbers[n+1].value,currentTime.value,rounding);
    field.evaluate(currentTime.value,y,candidate);

    std::optional<MpOdeTangent> qr;
    if(tangent)qr.emplace(n,bits);
    auto times=MpOdeJson::array(),samples=MpOdeJson::array(),matrices=MpOdeJson::array();
    auto growthRates=MpOdeJson::array();
    const auto appendSample=[&] {
        const auto timeSource=source(storePoint(*this,currentTime.value));
        auto row=MpOdeJson::array();
        for(std::size_t i=0;i<n;++i)row.push_back(source(storePoint(*this,y[i].value)));
        if(qr) {
            const auto matrix=qr->record(*this,y);
            mpfr_sub(duration.value,currentTime.value,numbers[n].value,rounding);
            mpfr_abs(duration.value,duration.value,rounding);
            if(!mpfr_zero_p(duration.value))growthRates=qr->growth(*this,duration.value);
            for(const auto& coefficient:matrix)matrices.push_back(coefficient);
        }
        for(const auto& coefficient:row)samples.push_back(coefficient);
        times.push_back(timeSource);
    };

    std::size_t accepted=0,rejected=0;
    std::string outcome="reached_last_sample";
    std::string execution="completed";
    std::string diagnostic;
    appendSample();
    try {
        for(std::size_t i=1;i<sampleTimes.size();++i) {
            const auto target=numbers[n+i].value;
            while(!mpfr_equal_p(currentTime.value,target)) {
                if(accepted+rejected==maximumSteps)throw Error(7,"MPFR ODE attempted-step budget exhausted.");
                mpfr_sub(remaining.value,target,currentTime.value,rounding);
                mpfr_add(end.value,currentTime.value,step.value,rounding);
                if(mpfr_cmpabs(step.value,remaining.value)>=0 || direction*mpfr_cmp(end.value,target)>=0) {
                    mpfr_set(step.value,remaining.value,rounding);
                    mpfr_set(end.value,target,rounding);
                }
                if(direction*mpfr_cmp(end.value,currentTime.value)<=0)
                    throw MpOdePrecisionLimit("The step cannot advance time at the requested working precision.");
                try {
                    if(radau)radau->attempt(currentTime.value,end.value,y,atol,rtol,candidate,error.value);
                    else midpoint->attempt(currentTime.value,end.value,step.value,y,atol,rtol,candidate,error.value);
                } catch(const Error& failure) {
                    if(failure.status!=2)throw;
                    ++rejected;
                    diagnostic=failure.what();
                    mpfr_div_2ui(step.value,step.value,1,rounding);
                    continue;
                }
                diagnostic.clear();
                if(mpfr_cmp_ui(error.value,1)<=0) {
                    ++accepted;
                    mpfr_set(currentTime.value,end.value,rounding);
                    y.swap(candidate);
                    mpfr_max(maxError.value,maxError.value,error.value,rounding);
                } else ++rejected;
                updateMpOdeStep(step.value,error.value,bits,errorPower);
            }
            appendSample();
        }
    } catch(const MpOdePrecisionLimit& failure) {
        execution="error";
        outcome="precision_limit";
        diagnostic=failure.what();
    } catch(const Error& failure) {
        if(failure.status!=2&&failure.status!=7)throw;
        const auto stepDiagnostic=std::string(failure.what());
        if(!diagnostic.empty())diagnostic+=" ";
        diagnostic+=stepDiagnostic;
        if(failure.status==7) {
            outcome="work_limit";
            execution="resource_limit";
        } else {
            outcome="domain_or_precision_limit";
            execution="error";
        }
    }
    auto conditionsJson=MpOdeJson::array();
    for(const auto& guard:conditions())
        conditionsJson.push_back({{"relation",guard.relation},{"expression",source(guard.expression)}});
    const bool completed=outcome=="reached_last_sample";
    const auto rows=times.size();
    auto result=MpOdeJson{{"abi","penta_mp_ode_v1"},{"method",stiff?(radauStages==4?"radau_iia_7":"radau_iia_5"):"midpoint_extrapolation_16_14"},
        {"execution",execution},{"outcome",outcome},{"diagnostic",diagnostic},
        {"coverage",completed?"complete_for_declared_scope":"partial"},
        {"evidence",completed?"numerical_convergence":"unchecked"},
        {"verification",completed?"numerical_convergence":"unchecked"},
        {"representation","mpfr_trajectory"},{"working_digits",digits},{"bit_precision",bits},
        {"rounding","nearest_even"},{"accepted_steps",accepted},{"rejected_steps",rejected},
        {"field_evaluations",field.evaluations},{"rows",rows},{"columns",n},
        {"times",std::move(times)},{"entries",std::move(samples)},
        {"tangent_entries",std::move(matrices)},{"growth_entries",std::move(growthRates)},
        {"conditions",MpOdeJson::array()},{"provenance_conditions",std::move(conditionsJson)},
        {"text",std::string(stiff?"MPFR Radau integration returned ":"MPFR nonstiff integration returned ")+
                    std::to_string(rows)+" of "+std::to_string(sampleTimes.size())+" requested states."}};
    result["mass_matrix_kind"]=!massOperator?"identity":
        massOperator->timeDependent()?"time_dependent_nonsingular":"constant_nonsingular";
    result["mass_real_coordinate_rank"]=n;
    if(massOperator)
        result["mass_reciprocal_condition_estimate_inf"]=source(storePoint(*this,massOperator->reciprocalCondition()));
    if(radau) {
        result["newton_iterations"]=radau->newtonIterations;
        result["local_error_indicator"]="unscaled_step_doubling";
    }
    if(completed)result["maximum_normalized_local_error"]=source(storePoint(*this,maxError.value));
    return result;
#else
    (void)rhs;
    (void)states;
    (void)time;
    (void)initial;
    (void)sampleTimes;
    (void)absoluteTolerance;
    (void)relativeTolerance;
    (void)parameters;
    (void)digits;
    (void)maximumSteps;
    (void)tangent;
    (void)method;
    (void)mass;
    throw Error(4,"Multiple-precision ODE integration requires the optional MPFR backend.");
#endif
}
