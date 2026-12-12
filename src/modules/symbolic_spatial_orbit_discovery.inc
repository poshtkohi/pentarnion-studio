// Included after the existing interval flow and periodic discovery helpers.
namespace spatial_orbit {
constexpr std::size_t maxSpatialStates=6;

struct Series {
    arb_poly_t value;
    Series() { arb_poly_init(value); }
    ~Series() { arb_poly_clear(value); }
    Series(const Series&) = delete;
    Series(Series&& other) noexcept : Series() { arb_poly_swap(value,other.value); }
};

bool evaluateSeries(ScalarContext& context,const IntervalExpression& expression,
                    const std::vector<Series>& input,arb_poly_t result,slong length,slong bits) {
    context.tick(static_cast<std::size_t>(length));
    using Op=IntervalExpression::Operation;
    switch(expression.operation) {
    case Op::constant:
        arb_poly_set_arb(result,expression.constant.value);
        return true;
    case Op::coordinate:
        arb_poly_set_trunc(result,input[expression.coordinate].value,length);
        return true;
    case Op::sum:
    case Op::product: {
        const bool isSum=expression.operation==Op::sum;
        if(isSum)arb_poly_zero(result);
        else arb_poly_one(result);
        Series part;
        for(const auto& operand:expression.operands) {
            if(!evaluateSeries(context,operand,input,part.value,length,bits))return false;
            if(isSum)arb_poly_add_series(result,result,part.value,length,bits);
            else arb_poly_mullow(result,result,part.value,length,bits);
        }
        return true;
    }
    case Op::power: {
        Series power;
        if(!evaluateSeries(context,expression.operands.front(),input,power.value,length,bits))return false;
        const int exponent=expression.exponent;
        if(exponent<0) {
            Ball constant;
            arb_poly_get_coeff_arb(constant.value,power.value,0);
            if(!arb_is_nonzero(constant.value))return false;
            arb_poly_inv_series(power.value,power.value,length,bits);
        }
        arb_poly_pow_ui_trunc_binexp(result,power.value,
            static_cast<ulong>(exponent<0?-exponent:exponent),length,bits);
        return true;
    }
    default:
        return false;
    }
}

class Field {
public:
    Field(ScalarContext& context,const Json& entries,const std::vector<std::string>& variables,slong bits)
        : context_(context),bits_(bits),n_(variables.size()) {
        std::size_t remaining=4096;
        const auto evaluator=[&](const Expr& expression) {
            return IntervalExpression(expressionGraph(context_,expression),variables,bits_,remaining);
        };
        for(const auto& entry:entries) {
            if(!entry.is_string())throw Error(1,"Spatial orbit discovery needs exact symbolic field components.");
            const auto expression=context_.parse(entry.get_ref<const std::string&>());
            field_.push_back(evaluator(expression));
            for(const auto& variable:variables)
                jacobian_.push_back(evaluator(context_.diff(expression,variable)));
        }
        for(const auto& condition:context_.conditions()) {
            if(condition.relation!="nonzero"&&condition.relation!="positive"&&condition.relation!="nonnegative")
                throw Error(1,"Spatial orbit discovery supports nonzero, positive and nonnegative source guards.");
            guards_.push_back({condition.relation,evaluator(condition.expression)});
        }
        if(context_.approximate()||context_.complex())
            throw Error(1,"Spatial orbit discovery requires an exact real rational field.");
    }

    bool value(const Balls& source,Balls& result) const {
        Ball b;
        for(const auto& guard:guards_) {
            if(!guard.expression.evaluate(context_,source,b.value,bits_))return false;
            if(guard.relation=="nonzero"&&!arb_is_nonzero(b.value))return false;
            if(guard.relation=="positive"&&!arb_is_positive(b.value))return false;
            if(guard.relation=="nonnegative"&&!arb_is_nonnegative(b.value))return false;
        }
        return values(field_,source,result);
    }

    bool linearization(const Balls& source,Balls& result) const {
        return values(jacobian_,source,result);
    }

    // All approximations are used only as centres of exact rational boxes.
    bool guess(Balls& state,double length,std::size_t pieces) const {
        const double step=length/static_cast<double>(pieces);
        Balls point(n_),gradient(n_);
        std::vector<double> x(n_),sample(n_),slopes(4*n_);
        for(std::size_t j=0;j<n_;++j)x[j]=arf_get_d(arb_midref(state[j].value),ARF_RND_NEAR);
        constexpr double weights[]{1.,2.,2.,1.};
        for(std::size_t slab=0;slab<pieces;++slab) {
            sample=x;
            for(std::size_t k=0;k<4;++k) {
                for(std::size_t j=0;j<n_;++j) {
                    if(!std::isfinite(sample[j]))return false;
                    arb_set_d(point[j].value,sample[j]);
                }
                if(!value(point,gradient))return false;
                for(std::size_t j=0;j<n_;++j) {
                    slopes[k*n_+j]=arf_get_d(arb_midref(gradient[j].value),ARF_RND_NEAR);
                    if(k<3)sample[j]=x[j]+step*(k==2?1.:0.5)*slopes[k*n_+j];
                }
            }
            for(std::size_t j=0;j<n_;++j)
                for(std::size_t k=0;k<4;++k)x[j]+=step*(weights[k]/6.)*slopes[k*n_+j];
        }
        for(std::size_t j=0;j<n_;++j) {
            if(!std::isfinite(x[j]))return false;
            arb_set_d(state[j].value,x[j]);
        }
        return true;
    }

    enum class Direction { forward, backward };

    bool flow(Balls& state,arb_srcptr period,std::size_t segments,std::size_t pieces,std::size_t order,
              std::size_t maximum,std::size_t& attempted,Balls* variations,
              const std::function<bool(const Balls&)>& inspectTube={},Direction direction=Direction::forward) const {
        Ball step,offsets;
        arb_div_ui(step.value,period,static_cast<ulong>(segments*pieces),bits_);
        if(!arb_is_positive(step.value))return false;
        if(direction==Direction::backward)arb_neg(step.value,step.value);
        arb_union(offsets.value,offsets.value,step.value,bits_);
        if(variations)
            for(std::size_t i=0;i<n_;++i)arb_one((*variations)[i*n_+i].value);
        for(std::size_t i=0;i<pieces;++i) {
            if(attempted==maximum)return false;
            ++attempted;
            Balls endpoint(n_),local(variations?n_*n_:0),tube;
            if(!slab(state,step.value,offsets.value,order,endpoint,local,inspectTube?&tube:nullptr)||
               (inspectTube&&!inspectTube(tube)))return false;
            state.swap(endpoint);
            if(variations) {
                Balls next(n_*n_);
                for(std::size_t r=0;r<n_;++r)
                    for(std::size_t c=0;c<n_;++c)
                        for(std::size_t k=0;k<n_;++k)
                            arb_addmul(next[r*n_+c].value,local[r*n_+k].value,(*variations)[k*n_+c].value,bits_);
                variations->swap(next);
            }
        }
        return true;
    }

private:
    bool values(const std::vector<IntervalExpression>& expressions,const Balls& points,Balls& output) const {
        for(std::size_t i=0;i<expressions.size();++i)
            if(!expressions[i].evaluate(context_,points,output[i].value,bits_)||
               !nonlinear_flow::bounded(output[i].value))return false;
        return true;
    }

    bool jets(const Balls& x,const Balls& w,std::size_t order,std::vector<Series>& state,
              std::vector<Series>& variation) const {
        for(std::size_t i=0;i<n_;++i)arb_poly_set_arb(state[i].value,x[i].value);
        for(std::size_t i=0;i<w.size();++i)arb_poly_set_arb(variation[i].value,w[i].value);
        Series expression,term,sum;
        Ball coefficient;
        std::vector<Series> derivatives(w.size());
        Balls nextState(n_),nextVariation(w.size());
        for(slong k=1;k<=static_cast<slong>(order);++k) {
            for(std::size_t i=0;i<n_;++i) {
                if(!evaluateSeries(context_,field_[i],state,expression.value,k,bits_))return false;
                arb_poly_get_coeff_arb(coefficient.value,expression.value,k-1);
                arb_div_ui(nextState[i].value,coefficient.value,static_cast<ulong>(k),bits_);
            }
            for(std::size_t i=0;i<w.size();++i)
                if(!evaluateSeries(context_,jacobian_[i],state,derivatives[i].value,k,bits_))return false;
            for(std::size_t i=0;i<w.size();++i) {
                const auto row=i/n_;
                const auto column=i%n_;
                arb_poly_zero(sum.value);
                for(std::size_t j=0;j<n_;++j) {
                    arb_poly_mullow(term.value,derivatives[row*n_+j].value,
                                   variation[j*n_+column].value,k,bits_);
                    arb_poly_add_series(sum.value,sum.value,term.value,k,bits_);
                }
                arb_poly_get_coeff_arb(coefficient.value,sum.value,k-1);
                arb_div_ui(nextVariation[i].value,coefficient.value,static_cast<ulong>(k),bits_);
            }
            for(std::size_t i=0;i<n_;++i)arb_poly_set_coeff_arb(state[i].value,k,nextState[i].value);
            for(std::size_t i=0;i<w.size();++i)
                arb_poly_set_coeff_arb(variation[i].value,k,nextVariation[i].value);
        }
        return true;
    }

    bool slab(const Balls& start,arb_srcptr step,arb_srcptr offsets,std::size_t order,
              Balls& endpoint,Balls& local,Balls* inspectedTube) const {
        Balls slopes(n_),tube(n_),image(n_),gradient(n_*n_);
        if(!value(start,slopes))return false;
        for(std::size_t i=0;i<n_;++i) {
            arb_set(tube[i].value,start[i].value);
            arb_addmul(tube[i].value,offsets,slopes[i].value,bits_);
            arb_union(tube[i].value,tube[i].value,start[i].value,bits_);
            nonlinear_flow::inflate(tube[i].value);
        }
        bool inclusion=false;
        for(std::size_t trial=0;trial<10;++trial) {
            if(!value(tube,slopes))return false;
            inclusion=true;
            for(std::size_t i=0;i<n_;++i) {
                arb_set(image[i].value,start[i].value);
                arb_addmul(image[i].value,offsets,slopes[i].value,bits_);
                inclusion=inclusion&&arb_contains(tube[i].value,image[i].value);
            }
            if(inclusion)break;
            for(std::size_t i=0;i<n_;++i) {
                arb_union(tube[i].value,tube[i].value,image[i].value,bits_);
                nonlinear_flow::inflate(tube[i].value);
            }
        }
        if(!inclusion||!values(jacobian_,tube,gradient))return false;

        // The same Lipschitz bound makes Picard a contraction and gives
        // ||W(t)-I||_infinity <= exp(L*t)-1 for the local variational flow.
        Magnitude norm,row,entry,length,scaled;
        for(std::size_t i=0;i<n_;++i) {
            mag_zero(row.value);
            for(std::size_t j=0;j<n_;++j) {
                arb_get_mag(entry.value,gradient[i*n_+j].value);
                mag_add(row.value,row.value,entry.value);
            }
            if(mag_cmp(row.value,norm.value)>0)mag_set(norm.value,row.value);
        }
        arb_get_mag(length.value,step);
        mag_mul(scaled.value,norm.value,length.value);
        if(mag_cmp_2exp_si(scaled.value,0)>=0)return false;
        Balls identity(local.size()),variationalTube(local.size());
        if(!local.empty()) {
            Ball exponent,growth;
            arf_set_mag(arb_midref(exponent.value),scaled.value);
            arb_expm1(growth.value,exponent.value,bits_);
            arb_get_mag(entry.value,growth.value);
            for(std::size_t i=0;i<local.size();++i) {
                if(i/n_==i%n_)arb_one(identity[i].value);
                arb_set(variationalTube[i].value,identity[i].value);
                arb_add_error_mag(variationalTube[i].value,entry.value);
            }
        }
        std::vector<Series> x(n_),xRemainder(n_),w(local.size()),wRemainder(local.size());
        if(!jets(start,identity,order,x,w)||
           !jets(tube,variationalTube,order+1,xRemainder,wRemainder))return false;
        if(!evaluateTaylor(x,xRemainder,step,order,endpoint)||!evaluateTaylor(w,wRemainder,step,order,local))
            return false;
        if(inspectedTube)inspectedTube->swap(tube);
        return true;
    }

    bool evaluateTaylor(const std::vector<Series>& polynomial,const std::vector<Series>& remainder,
                        arb_srcptr step,std::size_t order,Balls& result) const {
        Ball coefficient;
        for(std::size_t i=0;i<result.size();++i) {
            auto dest=result[i].value;
            arb_poly_get_coeff_arb(dest,remainder[i].value,static_cast<slong>(order+1));
            for(slong k=static_cast<slong>(order);k>=0;--k) {
                arb_poly_get_coeff_arb(coefficient.value,polynomial[i].value,k);
                arb_mul(dest,dest,step,bits_);
                arb_add(dest,dest,coefficient.value,bits_);
            }
            if(!nonlinear_flow::bounded(dest))return false;
        }
        return true;
    }

    ScalarContext& context_;
    slong bits_;
    std::size_t n_;
    std::vector<IntervalExpression> field_,jacobian_;
    std::vector<nonlinear_flow::Guard> guards_;
};

struct Section {
    Balls normal,embedding;
    Ball offset;
    std::size_t pivot;
    slong bits;

    Section(const std::vector<Rational>& coefficients,const Rational& constant,std::size_t index,slong precision)
        : normal(coefficients.size()),embedding(coefficients.size()),pivot(index),bits(precision) {
        Rational ratio;
        fmpq_div(ratio.value,constant.value,coefficients[pivot].value);
        arb_set_fmpq(offset.value,ratio.value,bits);
        for(std::size_t i=0;i<normal.size();++i) {
            arb_set_fmpq(normal[i].value,coefficients[i].value,bits);
            if(i==pivot)continue;
            fmpq_div(ratio.value,coefficients[i].value,coefficients[pivot].value);
            fmpq_neg(ratio.value,ratio.value);
            arb_set_fmpq(embedding[i].value,ratio.value,bits);
        }
    }

    Balls node(const Balls& coordinates,std::size_t index) const {
        Balls point(normal.size());
        if(index>0) {
            const auto first=index*normal.size()-1;
            for(std::size_t i=0;i<point.size();++i)arb_set(point[i].value,coordinates[first+i].value);
            return point;
        }
        arb_set(point[pivot].value,offset.value);
        for(std::size_t i=0,j=0;i<point.size();++i) {
            if(i==pivot)continue;
            arb_set(point[i].value,coordinates[j++].value);
            arb_addmul(point[pivot].value,embedding[i].value,point[i].value,bits);
        }
        return point;
    }

    bool transverse(const Field& field,const Balls& coordinates,Ball& speed) const {
        return normalSpeed(field,node(coordinates,0),speed);
    }

    bool normalSpeed(const Field& field,const Balls& state,Ball& speed) const {
        Balls tangent(normal.size());
        if(!field.value(state,tangent))return false;
        for(std::size_t i=0;i<normal.size();++i)
            arb_addmul(speed.value,normal[i].value,tangent[i].value,bits);
        return arb_is_nonzero(speed.value)!=0;
    }
};

bool shooting(const Field& field,const Section& section,const Balls& coordinates,std::size_t segments,
              std::size_t pieces,std::size_t order,std::size_t maximum,std::size_t& attempted,
              Balls& residual,Balls& jacobian) {
    const auto n=section.normal.size();
    const auto dimension=coordinates.size();
    const auto bits=section.bits;
    const auto period=coordinates.back().value;
    const bool differentiate=!jacobian.empty();
    for(std::size_t k=0;k<segments;++k) {
        const auto next=(k+1)%segments;
        auto endpoint=section.node(coordinates,k);
        const auto target=section.node(coordinates,next);
        Balls variation(n*n),velocity(n);
        if(!field.flow(endpoint,period,segments,pieces,order,maximum,attempted,
                       differentiate?&variation:nullptr))return false;
        if(differentiate&&!field.value(endpoint,velocity))return false;
        for(std::size_t row=0;row<n;++row) {
            arb_sub(residual[k*n+row].value,endpoint[row].value,target[row].value,bits);
            if(!differentiate)continue;
            const auto first=(k*n+row)*dimension;
            if(k==0) {
                for(std::size_t p=0,column=0;p<n;++p) {
                    if(p==section.pivot)continue;
                    auto item=jacobian[first+column++].value;
                    arb_set(item,variation[row*n+p].value);
                    arb_addmul(item,variation[row*n+section.pivot].value,section.embedding[p].value,bits);
                }
            } else {
                for(std::size_t column=0;column<n;++column)
                    arb_set(jacobian[first+k*n-1+column].value,variation[row*n+column].value);
            }
            if(next==0) {
                for(std::size_t p=0,column=0;p<n;++p) {
                    if(p==section.pivot)continue;
                    auto item=jacobian[first+column++].value;
                    if(row==section.pivot)arb_neg(item,section.embedding[p].value);
                    else if(row==p)arb_set_si(item,-1);
                }
            } else {
                arb_set_si(jacobian[first+next*n-1+row].value,-1);
            }
            arb_div_ui(jacobian[first+dimension-1].value,velocity[row].value,static_cast<ulong>(segments),bits);
        }
    }
    return true;
}

std::string_view closeOrbit(ScalarContext& context,const Enclosure& seed,const Balls& residual,
                            const Balls& jacobian,slong bits,Balls& verified,Ball& contraction,
                            std::optional<std::size_t>* separatingCoordinate=nullptr) {
    const auto n=seed.box.size();
    Mat centre(static_cast<slong>(n)),inverse(static_cast<slong>(n));
    Endpoint scaled;
    Integer rounded;
    constexpr slong inverseGridBits=96;
    for(std::size_t i=0;i<n;++i)
        for(std::size_t j=0;j<n;++j) {
            const auto entry=jacobian[i*n+j].value;
            if(!nonlinear_flow::bounded(entry))return "unbounded_shooting_derivative";
            // The proof permits any nonsingular preconditioner. A fixed dyadic
            // grid prevents tiny midpoint exponents from expanding large integers.
            arf_mul_2exp_si(scaled.value,arb_midref(entry),inverseGridBits);
            arf_get_fmpz(rounded.value,scaled.value,ARF_RND_NEAR);
            auto* rational=fmpq_mat_entry(centre.value,static_cast<slong>(i),static_cast<slong>(j));
            fmpq_set_fmpz(rational,rounded.value);
            fmpq_div_2exp(rational,rational,inverseGridBits);
        }
    context.tick(n*n*n);
    if(!fmpq_mat_inv(inverse.value,centre.value))return "singular_shooting_preconditioner";

    Balls preconditioner(n*n),delta(n),radii(n);
    for(std::size_t i=0;i<n;++i) {
        arb_sub(delta[i].value,seed.box[i].value,seed.center[i].value,bits);
        arb_sub(radii[i].value,seed.upper[i].value,seed.lower[i].value,bits);
        arb_mul_2exp_si(radii[i].value,radii[i].value,-1);
        if(!arb_is_positive(radii[i].value))return "seed_interval_too_narrow";
        for(std::size_t j=0;j<n;++j)
            arb_set_fmpq(preconditioner[i*n+j].value,
                         fmpq_mat_entry(inverse.value,static_cast<slong>(i),static_cast<slong>(j)),bits);
    }

    Ball derivative,contribution,one,rowNorm;
    arb_one(one.value);
    Magnitude worst,rowUpper;
    bool interior=true;
    for(std::size_t i=0;i<n;++i) {
        context.tick(n*n);
        auto image=verified[i].value;
        arb_set(image,seed.center[i].value);
        arb_zero(rowNorm.value);
        for(std::size_t j=0;j<n;++j) {
            arb_submul(image,preconditioner[i*n+j].value,residual[j].value,bits);
            arb_set_ui(derivative.value,i==j?1:0);
            for(std::size_t k=0;k<n;++k)
                if(!arb_is_zero(jacobian[k*n+j].value))
                    arb_submul(derivative.value,preconditioner[i*n+k].value,jacobian[k*n+j].value,bits);
            arb_addmul(image,derivative.value,delta[j].value,bits);
            arb_abs(contribution.value,derivative.value);
            arb_mul(contribution.value,contribution.value,radii[j].value,bits);
            arb_add(rowNorm.value,rowNorm.value,contribution.value,bits);
        }
        arb_div(rowNorm.value,rowNorm.value,radii[i].value,bits);
        arb_get_mag(rowUpper.value,rowNorm.value);
        if(mag_cmp(rowUpper.value,worst.value)>0)mag_set(worst.value,rowUpper.value);
        if(separatingCoordinate&&!arb_overlaps(seed.box[i].value,image)) {
            *separatingCoordinate=i;
            return "shooting_disjoint";
        }
        interior=interior&&arb_lt(seed.lower[i].value,image)&&arb_lt(image,seed.upper[i].value);
    }
    if(!mag_is_finite(worst.value))return "unbounded_shooting_derivative";
    arf_set_mag(arb_midref(contraction.value),worst.value);
    if(!arb_lt(contraction.value,one.value))return "shooting_contraction_unproved";
    if(!interior)return "shooting_inclusion_unproved";
    return "periodic_orbit_discovered";
}

#include "symbolic_spatial_orbit_search.inc"
#include "symbolic_regional_orbits.inc"

Json discover(ScalarContext& context,const Json& request,bool global=false) {
    const auto variables=request.at("variables").get<std::vector<std::string>>();
    const auto n=variables.size();
    const auto& entries=request.at("entries");
    const auto& normal=request.at("section");
    const auto& lower=request.at("lower");
    const auto& upper=request.at("upper");
    const auto bits=request.value("bits",std::size_t{128});
    const auto precision=static_cast<slong>(bits);
    const auto segments=request.value("segments",std::size_t{8});
    const auto pieces=request.value("pieces",std::size_t{12});
    const auto order=request.value("order",std::size_t{5});
    const auto maximum=request.value("max_steps",global?std::size_t{4096}:std::size_t{2048});
    const auto least=request.value("least_period",global?std::size_t{1}:std::size_t{0});
    const auto leastPieces=request.value("least_period_pieces",std::size_t{96});
    const auto returnLinearization=request.value("return_linearization",std::size_t{0});
    if(returnLinearization>1)throw Error(1,"Use return_linearization=0 or 1.");
    if(least>1||leastPieces<8||leastPieces>512)
        throw Error(1,"Use least_period=0 or 1 and 8..512 pieces for the continuous nonreturn check.");
    auto distinct=variables;
    std::sort(distinct.begin(),distinct.end());
    const auto lengthIs=[n](const Json& array){return array.is_array()&&array.size()==n;};
    if(context.approximate()||context.complex()||n<2||n>maxSpatialStates||
       std::adjacent_find(distinct.begin(),distinct.end())!=distinct.end()||
       !lengthIs(entries)||!lengthIs(normal)||!lengthIs(lower)||!lengthIs(upper)||
       bits<64||bits>512||segments<2||segments>16||pieces<2||pieces>96||
       order<3||order>8||maximum<1||maximum>(global?32768u:4096u))
        throw Error(1,"Use 2 to 6 distinct exact real states, 2..16 shooting segments, 2..96 pieces, and Taylor order 3..8.");
    ScalarContext endpointContext(false,[&](std::size_t work){context.tick(work);});
    std::vector<Rational> coefficients(n);
    Rational offset,radius,absNormal,largest;
    std::size_t pivot=0;
    for(std::size_t i=0;i<n;++i) {
        readRational(endpointContext,normal.at(i),coefficients[i].value);
        fmpq_abs(absNormal.value,coefficients[i].value);
        if(fmpq_cmp(absNormal.value,largest.value)>0) {
            fmpq_set(largest.value,absNormal.value);
            pivot=i;
        }
    }
    if(fmpq_is_zero(largest.value))throw Error(1,"The section normal must be nonzero.");
    readRational(endpointContext,request.value("offset",Json("0")),offset.value);
    readRational(endpointContext,request.value("node_radius",Json("1/1000")),radius.value);
    if(fmpq_sgn(radius.value)<=0)throw Error(1,"Use a strictly positive shooting node radius.");
    Section section(coefficients,offset,pivot,precision);
    Box domain(n*segments);
    for(std::size_t i=0;i<n;++i) {
        auto& interval=domain[i==n-1?domain.size()-1:i];
        readRational(endpointContext,lower.at(i),interval.lower.value);
        readRational(endpointContext,upper.at(i),interval.upper.value);
        if(fmpq_cmp(interval.lower.value,interval.upper.value)>=0)
            throw Error(1,"Every spatial orbit seed interval must have positive width.");
    }
    if(fmpq_sgn(domain.back().lower.value)<=0)throw Error(1,"The seed period interval must be strictly positive.");
    const auto requireConstantGeometry=[&] {
        if(endpointContext.approximate()||!endpointContext.conditions().empty())
            throw Error(1,"Section and shooting geometry must be unguarded exact rational constants.");
    };
    requireConstantGeometry();
    Field field(context,entries,variables,precision);
    const SearchSettings settings{segments,pieces,order,maximum,least!=0,leastPieces,returnLinearization!=0};
    if(global) {
        Box initial(domain.begin(),domain.begin()+static_cast<std::ptrdiff_t>(n-1));
        initial.push_back(domain.back());
        return search(context,request,field,section,std::move(initial),settings);
    }
    auto result=base("rigorous_spatial_periodic_orbit_discovery","partial");
    result["state_count"]=n;
    result["segments"]=segments;
    result["working_precision_bits"]=bits;
    result["orbit_exists"]=0;
    result["unique_in_shooting_box"]=0;
    result["section_transverse"]=0;
    result["has_binary64_period"]=0;
    result["least_period_verified"]=0;
    result["method"]="Arb Taylor flow and variational enclosures with exact rational preconditioned multiple shooting";
    Json data={{"section_pivot",variables[pivot]},{"section_normal",normal},
               {"section_offset",nonlinear_flow::rationalSource(offset)},
               {"least_period_verified",false},
               {"pieces_per_segment",pieces},{"taylor_order",order}};
    std::size_t attempted=0;
    const auto finish=[&](std::string_view outcome,bool success=false) {
        result["outcome"]=outcome;
        result["orbit_exists"]=success?1:0;
        result["unique_in_shooting_box"]=success?1:0;
        result["steps_attempted"]=attempted;
        if(settings.returnLinearization&&!data.contains("return_map"))
            data["return_map"]={{"status","unresolved"},{"reason",outcome}};
        result["return_map_verified"]=returnLinearizationProved(data)?1:0;
        result["return_map_status"]=data.contains("return_map")?data.at("return_map").at("status").get<std::string>():
                                                               "not_requested";
        result["verification"]=success?"interval_certified":"unresolved";
        result["coverage"]=success?"complete_within_stated_domain_or_search_class":"partial";
        result["data"]=data;
        result["proof_report"]=data.dump();
        result["text"]=success?"A nonstationary spatial periodic orbit is certified in the shooting box.":
            "Spatial orbit discovery is inconclusive: "+std::string(outcome)+".";
        return result;
    };
    const auto width=domain.size();
    const Enclosure first(domain,precision);
    Ball crossing;
    if(!section.transverse(field,first.box,crossing))return finish("section_transversality_unproved");
    result["section_transverse"]=1;
    Balls sectionSpeed(1);
    arb_set(sectionSpeed.front().value,crossing.value);
    data["section_speed"]=bounds(sectionSpeed,precision).front();

    auto guessed=section.node(first.center,0);
    const double segmentLength=arf_get_d(arb_midref(first.center.back().value),ARF_RND_NEAR)/
        static_cast<double>(segments);
    const auto supplied=request.find("nodes");
    if(supplied!=request.end()&&(!supplied->is_array()||supplied->size()!=(segments-1)*n))
        throw Error(1,"Use a shooting node matrix with segments-1 rows and one column per state.");
    for(std::size_t k=1;k<segments;++k) {
        if(supplied==request.end()&&!field.guess(guessed,segmentLength,std::max<std::size_t>(pieces,32)))
            return finish("node_seed_integration_failed");
        for(std::size_t i=0;i<n;++i) {
            Rational center;
            if(supplied==request.end())arf_get_fmpq(center.value,arb_midref(guessed[i].value));
            else readRational(endpointContext,supplied->at((k-1)*n+i),center.value);
            auto& box=domain[k*n-1+i];
            fmpq_sub(box.lower.value,center.value,radius.value);
            fmpq_add(box.upper.value,center.value,radius.value);
        }
    }
    requireConstantGeometry();

    const Enclosure seed(domain,precision);
    data["shooting_seed"]=bounds(seed.box,precision);
    Balls residual(width),range(width),jacobian(width*width),noDerivative;
    if(!shooting(field,section,seed.center,segments,pieces,order,maximum,attempted,residual,noDerivative)||
       !shooting(field,section,seed.box,segments,pieces,order,maximum,attempted,range,jacobian))
        return finish(attempted==maximum?"step_budget_exhausted":"validated_shooting_flow_unproved");
    Balls image(width),factor(1);
    const auto outcome=closeOrbit(context,seed,residual,jacobian,precision,image,factor.front());
    data["contraction_bound"]=bounds(factor,precision).front().back();
    if(outcome!="periodic_orbit_discovered")return finish(outcome);
    data["fixed_point_exists"]=true;
    data["fixed_point_unique_in_shooting_box"]=true;
    data["nonstationary"]=true;
    data["shooting_enclosure"]=bounds(image,precision);
    data["initial_state"]=bounds(section.node(image,0),precision);
    periodic_discovery::retainInterval(result,"period_bounds","period_lower","period_upper","has_binary64_period",
                                       image.back().value,precision);
    data["period"]=result["period_bounds"];
    if(settings.verifyLeastPeriod) {
        Json leastEvidence;
        try {
            leastEvidence=leastPeriod(field,section,image,settings,attempted);
        } catch(const Error& error) {
            if(error.status!=7)throw;
            leastEvidence={{"status","unresolved"},{"reason","symbolic_work_limit"}};
        }
        const bool proved=leastEvidence.at("status")=="proved";
        data["least_period_verified"]=proved;
        data["least_period"]=std::move(leastEvidence);
        result["least_period_verified"]=proved?1:0;
    }
    if(settings.returnLinearization)
        data["return_map"]=checkedReturnLinearization(context,field,section,image,settings,attempted,
                                                      result.at("least_period_verified")==1);
    return finish(outcome,true);
}

} // namespace spatial_orbit
