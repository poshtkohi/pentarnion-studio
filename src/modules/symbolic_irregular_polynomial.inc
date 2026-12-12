// Sectorial primitives of polynomial exponential modes in the reciprocal coordinate.
namespace irregular_polynomial {
using fuchsian_transport::Matrix;
using fuchsian_transport::Point;
using fuchsian_transport::toBall;

bool zero(const Point& value) {
    return fmpq_is_zero(value.x.value)&&fmpq_is_zero(value.y.value);
}

Point product(const Point& a,const Point& b) {
    Point result;
    Rational temp;
    fmpq_mul(result.x.value,a.x.value,b.x.value);
    fmpq_mul(temp.value,a.y.value,b.y.value);
    fmpq_sub(result.x.value,result.x.value,temp.value);
    fmpq_mul(result.y.value,a.x.value,b.y.value);
    fmpq_mul(temp.value,a.y.value,b.x.value);
    fmpq_add(result.y.value,result.y.value,temp.value);
    return result;
}

Rational norm1(const Point& value) {
    Rational norm,component;
    fmpq_abs(norm.value,value.x.value);
    fmpq_abs(component.value,value.y.value);
    fmpq_add(norm.value,norm.value,component.value);
    return norm;
}

Point scale(const Point& value,slong factor) {
    Point result;
    fmpq_mul_si(result.x.value,value.x.value,factor);
    fmpq_mul_si(result.y.value,value.y.value,factor);
    return result;
}

std::deque<ComplexBall> coefficientBalls(std::span<const Point> coefficients,slong bits) {
    std::deque<ComplexBall> result;
    for(const auto& coefficient:coefficients) {
        result.emplace_back();
        toBall(result.back().value,coefficient,bits);
    }
    return result;
}

struct Integrand {
    ScalarContext& context;
    std::deque<ComplexBall> phase,amplitude;
    slong minPower;
    std::exception_ptr failure{};
};

void horner(acb_t output,const std::deque<ComplexBall>& coefficients,const acb_t argument,slong bits) {
    acb_zero(output);
    for(auto it=coefficients.rbegin();it!=coefficients.rend();++it) {
        acb_mul(output,output,argument,bits);
        acb_add(output,output,it->value,bits);
    }
}

int evaluateContour(acb_ptr output,const acb_t argument,void* data,slong order,slong bits) {
    auto& integrand=*static_cast<Integrand*>(data);
    if(integrand.failure||order>1) {
        for(slong i=0;i<std::max<slong>(1,order);++i)acb_indeterminate(output+i);
        return 0;
    }
    try {
        integrand.context.tick(1+integrand.phase.size()+integrand.amplitude.size());
        if(integrand.minPower<0&&acb_contains_zero(argument)) {
            acb_indeterminate(output);
            return 0;
        }
        ComplexBall phase,amplitude,power;
        horner(phase.value,integrand.phase,argument,bits);
        acb_exp(phase.value,phase.value,bits);
        horner(amplitude.value,integrand.amplitude,argument,bits);
        if(integrand.minPower) {
            acb_pow_si(power.value,argument,integrand.minPower,bits);
            acb_mul(amplitude.value,amplitude.value,power.value,bits);
        }
        acb_mul(output,phase.value,amplitude.value,bits);
    } catch(...) {
        integrand.failure=std::current_exception();
        acb_indeterminate(output);
    }
    return 0;
}

Rational amplitudeBound(std::span<const Point> amplitude,slong minPower,const Point& ray) {
    Rational norm=norm1(ray),inverse,absSquared,temp,bound;
    fmpq_mul(absSquared.value,ray.x.value,ray.x.value);
    fmpq_mul(temp.value,ray.y.value,ray.y.value);
    fmpq_add(absSquared.value,absSquared.value,temp.value);
    fmpq_div(inverse.value,norm.value,absSquared.value);
    for(std::size_t i=0;i<amplitude.size();++i) {
        const auto m=minPower+static_cast<slong>(i);
        const auto coefficient=norm1(amplitude[i]);
        fmpq_pow_si(temp.value,m<0?inverse.value:norm.value,m<0?-m:m);
        fmpq_mul(temp.value,temp.value,coefficient.value);
        fmpq_add(bound.value,bound.value,temp.value);
    }
    fmpq_mul(bound.value,bound.value,norm.value);
    return bound;
}

struct Tail {
    slong radius=1;
    Magnitude bound;
};

bool chooseTail(ScalarContext& context,Tail& tail,std::span<const Point> phase,
                std::span<const Point> amplitude,slong minPower,const Point& ray,slong bits) {
    const auto degree=static_cast<slong>(phase.size()-1);
    Rational lower,rate;
    Point power;
    fmpq_one(power.x.value);
    for(slong j=0;j<=degree;++j) {
        const auto term=product(phase[static_cast<std::size_t>(j)],power);
        if(j==degree) {
            if(fmpq_sgn(term.x.value)>=0)
                throw Error(1,"Each nonzero coupling must have strict leading exponential decay on both supplied rays.");
            fmpq_neg(rate.value,term.x.value);
            fmpq_div_2exp(rate.value,rate.value,1);
        } else {
            Rational x;
            fmpq_abs(x.value,term.x.value);
            fmpq_add(lower.value,lower.value,x.value);
        }
        const auto next=product(power,ray);
        fmpq_set(power.x.value,next.x.value);
        fmpq_set(power.y.value,next.y.value);
    }

    const auto k=amplitudeBound(amplitude,minPower,ray);
    const auto m=std::max<slong>(0,minPower+static_cast<slong>(amplitude.size())-1);
    Rational r,leading,exponential,slope,scale,scratch;
    Ball expBall,factor;
    const auto workBits=bits+32;
    for(slong radius=1;radius<=(1L<<20);radius*=2) {
        context.tick();
        fmpq_set_si(r.value,radius,1);
        fmpq_mul(leading.value,rate.value,r.value);
        if(fmpq_cmp(lower.value,leading.value)>0)continue;

        fmpq_pow_si(scratch.value,r.value,degree-1);
        fmpq_mul(slope.value,scratch.value,rate.value);
        fmpq_mul_si(slope.value,slope.value,degree);
        fmpq_set_si(scratch.value,m,static_cast<ulong>(radius));
        fmpq_sub(slope.value,slope.value,scratch.value);
        if(fmpq_sgn(slope.value)<=0)continue;

        // Re(P(ray*t)) <= -rate*t^d. Convexity of t^d and concavity of log(t)
        // give the exponential tail K*r^M*exp(-rate*r^d)/(rate*d*r^(d-1)-M/r).
        fmpq_pow_si(exponential.value,r.value,degree);
        fmpq_mul(exponential.value,exponential.value,rate.value);
        fmpq_neg(exponential.value,exponential.value);
        fmpq_pow_si(scale.value,r.value,m);
        fmpq_mul(scale.value,scale.value,k.value);
        fmpq_div(scale.value,scale.value,slope.value);
        arb_set_fmpq(expBall.value,exponential.value,workBits);
        arb_exp(expBall.value,expBall.value,workBits);
        arb_set_fmpq(factor.value,scale.value,workBits);
        arb_mul(expBall.value,expBall.value,factor.value,workBits);
        if(!arb_is_finite(expBall.value))continue;
        arb_get_mag(tail.bound.value,expBall.value);
        if(mag_cmp_2exp_si(tail.bound.value,-bits-8)<=0) {
            tail.radius=radius;
            return true;
        }
    }
    return false;
}

bool integrateBridge(ScalarContext& context,acb_t output,std::span<const Point> phase,
                     std::span<const Point> amplitude,slong minPower,const std::vector<Point>& vertices,slong bits) {
    Integrand integrand{context,coefficientBalls(phase,bits+32),coefficientBalls(amplitude,bits+32),minPower};
    acb_calc_integrate_opt_t options;
    acb_calc_integrate_opt_init(options);
    options->eval_limit=8192;
    options->depth_limit=256;
    options->use_heap=1;
    Magnitude tolerance;
    mag_set_ui_2exp_si(tolerance.value,1,-bits-8);
    ComplexBall start,end,part;
    acb_zero(output);
    const Point origin;
    for(std::size_t i=1;i<vertices.size();++i) {
        const auto& a=vertices[i-1];
        const auto& b=vertices[i];
        if(minPower<0&&fuchsian_transport::meetsPole(a,b,origin))
            throw Error(1,"A bridge segment touches the Laurent pole at u=0. Supply bridge vertices avoiding it.");
        if(fuchsian_transport::equal(a,b))continue;
        context.tick();
        toBall(start.value,a,bits+32);
        toBall(end.value,b,bits+32);
        const auto status=acb_calc_integrate(part.value,evaluateContour,&integrand,start.value,end.value,
                                            bits+8,tolerance.value,options,bits+32);
        if(integrand.failure)std::rethrow_exception(integrand.failure);
        if(status!=ARB_CALC_SUCCESS||!acb_is_finite(part.value))return false;
        acb_add(output,output,part.value,bits+32);
    }
    return true;
}

#include "symbolic_irregular_strict_upper.inc"

Json enclose(ScalarContext& context,const Json& request) {
    const auto order=request.value("rows",0L),degree=request.value("columns",0L);
    const auto split=request.value("split",0L),terms=request.value("coupling_columns",0L);
    const auto strict=request.value("strict_upper",0L),stepsLimit=request.value("max_steps",1024L);
    const auto minPower=request.value("min_power",0L),bits=request.value("bits",128L);
    const auto& rays=request.at("rays");
    const auto& bridge=request.value("bridge",Json::array());
    if(order<2||order>8||degree<1||degree>8||strict<0||strict>1||
       (strict?(split!=0||stepsLimit<1||stepsLimit>4096):(split<1||split>=order||request.contains("max_steps")))||
       terms<1||terms>16||minPower< -8||minPower>8||bits<32||bits>512||
       !rays.is_array()||rays.size()!=4||!bridge.is_array()||bridge.size()%2||bridge.size()>24||
       context.complex()||context.approximate()||!context.conditions().empty())
        throw Error(1,"Use exact polynomial modes of degree 1..8, two complex rays, up to twelve bridge vertices, and 32..512 bits.");
    const auto modes=fuchsian_singular_connection::readComplexEntries(context,request.at("entries"),
        request.value("imaginary_modes",Json::array()),static_cast<std::size_t>(order*degree));
    const auto rows=strict?order*(order-1)/2:split*(order-split);
    const auto coupling=fuchsian_singular_connection::readComplexEntries(context,request.at("coupling"),
        request.value("imaginary_coupling",Json::array()),static_cast<std::size_t>(rows*terms));
    const auto rayA=fuchsian_transport::readPoint(context,rays,0),rayB=fuchsian_transport::readPoint(context,rays,2);
    if(zero(rayA)||zero(rayB))throw Error(1,"The sector rays must be nonzero.");
    std::vector<Point> waypoints;
    for(std::size_t i=0;i<bridge.size();i+=2)waypoints.push_back(fuchsian_transport::readPoint(context,bridge,i));
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"Sectorial connection coefficients must be closed exact Gaussian rationals.");

    slong covering=0;
    for(slong i=0;i<order;++i)for(slong k=1;k<=degree;++k)
        if(!zero(modes[static_cast<std::size_t>(i*degree+k-1)]))covering=std::gcd(covering,k);
    if(strict)return strict_upper::enclose(context,order,degree,terms,minPower,bits,stepsLimit,covering,
                                           modes,coupling,rayA,rayB,waypoints);
    Matrix connection(order);
    acb_mat_one(connection.value);
    auto tails=Json::array();
    auto result=base("rigorous_enclosure","polynomial_exponential_triangular_sector_connection");
    result["coefficient_domain"]="complex_rectangular_enclosure";
    const auto unresolved=[&](std::string_view status,std::string_view message) {
        result.update({{"execution","partial"},{"outcome",status},{"diagnostic",message},{"evidence","unchecked"}});
        return result;
    };

    for(slong i=0;i<split;++i)for(slong j=split;j<order;++j) {
        const auto offset=static_cast<std::size_t>((i*(order-split)+j-split)*terms);
        const auto fullAmplitude=std::span<const Point>(coupling).subspan(offset,static_cast<std::size_t>(terms));
        const auto first=std::find_if_not(fullAmplitude.begin(),fullAmplitude.end(),zero);
        if(first==fullAmplitude.end())continue;
        for(slong k=0;k<terms;++k)
            if(!zero(fullAmplitude[static_cast<std::size_t>(k)]))
                covering=std::gcd(covering,minPower+k+1);
        const auto trim=static_cast<std::size_t>(first-fullAmplitude.begin());
        const auto last=std::find_if_not(fullAmplitude.rbegin(),fullAmplitude.rend(),zero).base();
        const std::span<const Point> amplitude(first,last);
        const auto activePower=minPower+static_cast<slong>(trim);

        std::vector<Point> phase(static_cast<std::size_t>(degree+1));
        for(slong k=1;k<=degree;++k)
            fuchsian_transport::difference(phase[static_cast<std::size_t>(k)],
                modes[static_cast<std::size_t>(j*degree+k-1)],modes[static_cast<std::size_t>(i*degree+k-1)]);
        while(phase.size()>1&&zero(phase.back()))phase.pop_back();
        if(phase.size()==1)throw Error(1,"A nonzero coupling needs distinct exponential polynomials.");
        Tail a,b;
        if(!chooseTail(context,a,phase,amplitude,activePower,rayA,bits)||
           !chooseTail(context,b,phase,amplitude,activePower,rayB,bits))
            return unresolved("tail_bound_limit","Could not certify both exponential tails within the permitted cutoff.");

        // Y_B = Y_A C for primitives vanishing on rays A and B.
        // C_ij is the integral from infinity on B to infinity on A.
        std::vector<Point> vertices;
        vertices.reserve(waypoints.size()+2);
        vertices.push_back(scale(rayB,b.radius));
        for(const auto& waypoint:waypoints)vertices.push_back(waypoint);
        vertices.push_back(scale(rayA,a.radius));
        auto output=acb_mat_entry(connection.value,i,j);
        if(!integrateBridge(context,output,phase,amplitude,activePower,vertices,bits))
            return unresolved("quadrature_limit","The bridge integration did not meet its requested enclosure accuracy.");
        mag_add(a.bound.value,a.bound.value,b.bound.value);
        acb_add_error_mag(output,a.bound.value);
        tails.push_back({{"row",i+1},{"column",j+1},{"radius_a",a.radius},{"radius_b",b.radius},
                         {"difference_degree",phase.size()-1},{"each_tail_error_exp2",-bits-8}});
    }
    fuchsian_transport::writeMatrixBounds(context,result,connection,bits+32);
    result.update({{"outcome","enclosed"},{"verification","interval_certified"},
        {"evidence","exact_decay_and_interval_certified"},{"matrix_order",order},
        {"working_precision_bits",bits+32},{"common_pullback_degree",std::max<slong>(1,covering)},
        {"tail_certificates",std::move(tails)},
        {"method","Exact decay sectors and certified polygonal quadrature"}});
    result["text"]="Certified connection between decay-normalized triangular sector frames.";
    return result;
}
} // namespace irregular_polynomial
