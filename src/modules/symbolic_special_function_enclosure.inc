// Included by symbolic_flint.cpp after the complex rectangular arithmetic.
namespace special_function {

struct Series {
    acb_poly_t value;
    Series() { acb_poly_init(value); }
    ~Series() { acb_poly_clear(value); }
    Series(const Series&) = delete;
    Series& operator=(const Series&) = delete;
};

enum class Family { Gamma, ReciprocalGamma, LogGamma, Digamma, Zeta, HurwitzZeta,
    Erf, Erfc, Erfi, SinPi, CosPi, SincPi, FresnelS, FresnelC, AiryAi, AiryBi, BesselJ, BesselY, BesselI, BesselK,
    Hyper0F1, Hyper1F1, Hyper2F1, TricomiU, Dilogarithm, ErfcxAsymptotic };

struct Function {
    std::string_view name;
    Family family;
    std::size_t parameters=0;
    bool regularizable=false;
};

constexpr Function functions[]{
    {"gamma",Family::Gamma},{"rgamma",Family::ReciprocalGamma},{"loggamma",Family::LogGamma},
    {"digamma",Family::Digamma},{"zeta",Family::Zeta},{"hurwitz_zeta",Family::HurwitzZeta,1},
    {"erf",Family::Erf},{"erfc",Family::Erfc},{"erfi",Family::Erfi},
    {"sinpi",Family::SinPi},{"cospi",Family::CosPi},{"sincpi",Family::SincPi},{"fresnel_s",Family::FresnelS},{"fresnel_c",Family::FresnelC},
    {"airy_ai",Family::AiryAi},{"airy_bi",Family::AiryBi},{"bessel_j",Family::BesselJ,1},
    {"bessel_y",Family::BesselY,1},{"bessel_i",Family::BesselI,1},{"bessel_k",Family::BesselK,1},
    {"hypergeometric_0f1",Family::Hyper0F1,1,true},{"hypergeometric_1f1",Family::Hyper1F1,2,true},
    {"hypergeometric_2f1",Family::Hyper2F1,3,true},{"tricomi_u",Family::TricomiU,2},
    {"dilog",Family::Dilogarithm},{"erfcx_asymptotic",Family::ErfcxAsymptotic}
};

bool positiveRayClear(acb_srcptr z) {
    Ball one;
    arb_one(one.value);
    return arb_is_nonzero(acb_imagref(z))||arb_lt(acb_realref(z),one.value);
}

bool negativeRayClear(acb_srcptr z) {
    return arb_is_nonzero(acb_imagref(z))||arb_is_positive(acb_realref(z));
}

bool gammaPole(acb_srcptr z) {
    return arb_contains_zero(acb_imagref(z))&&!arb_is_positive(acb_realref(z))&&
           arb_contains_int(acb_realref(z));
}

bool includesRealInteger(acb_srcptr z,slong value) {
    return arb_contains_zero(acb_imagref(z))&&arb_contains_si(acb_realref(z),value);
}

bool inResourceBox(acb_srcptr z) {
    Ball lower,upper;
    arb_set_si(lower.value,-64);
    arb_set_si(upper.value,64);
    return arb_gt(acb_realref(z),lower.value)&&arb_lt(acb_realref(z),upper.value)&&
           arb_gt(acb_imagref(z),lower.value)&&arb_lt(acb_imagref(z),upper.value);
}

void jet(acb_poly_t series,acb_srcptr center,slong slope) {
    acb_poly_set_acb(series,center);
    if(slope) acb_poly_set_coeff_si(series,1,slope);
}

using Bessel = void (*)(acb_ptr,acb_srcptr,acb_srcptr,slong);

void besselArgumentDerivative(acb_t value,Bessel function,Family family,acb_srcptr nu,
                              acb_srcptr z,slong order,slong bits) {
    ComplexBall shifted,term;
    acb_zero(value);
    slong coefficient=1;
    for(slong k=0;k<=order;++k) {
        acb_add_si(shifted.value,nu,-order+2*k,bits);
        function(term.value,shifted.value,z,bits);
        const bool negative=family==Family::BesselK ? order%2!=0 :
            (family==Family::BesselJ||family==Family::BesselY)&&k%2!=0;
        acb_mul_si(term.value,term.value,negative?-coefficient:coefficient,bits);
        acb_add(value,value,term.value,bits);
        coefficient=coefficient*(order-k)/(k+1);
    }
    acb_mul_2exp_si(value,value,-order);
}

void besselOrderSeries(acb_poly_t result,Family family,acb_srcptr nu,acb_srcptr z,
                       slong slope,slong length,slong bits) {
    // J_nu(z), I_nu(z) = (z/2)^nu times regularized 0F1(1+nu; +/- z^2/4).
    Series exponent,base,power,argument,image;
    acb_poly_struct lower[2];
    for(auto& item:lower) acb_poly_init(&item);
    ComplexBall half,square,shifted;
    acb_mul_2exp_si(half.value,z,-1);
    acb_mul(square.value,half.value,half.value,bits);
    if(family==Family::BesselJ) acb_neg(square.value,square.value);
    acb_add_si(shifted.value,nu,1,bits);
    jet(exponent.value,nu,slope);
    jet(&lower[0],shifted.value,slope);
    acb_poly_one(&lower[1]);
    acb_poly_set_acb(base.value,half.value);
    acb_poly_set_acb(argument.value,square.value);
    acb_poly_pow_series(power.value,base.value,exponent.value,length,bits);
    acb_hypgeom_pfq_series_direct(image.value,nullptr,0,lower,2,argument.value,1,-1,length,bits);
    for(auto& item:lower) acb_poly_clear(&item);
    acb_poly_mullow(result,power.value,image.value,length,bits);
}

void besselOrderDerivative(acb_t value,Family family,acb_srcptr nu,acb_srcptr z,slong order,slong bits) {
    Series result;
    if(family==Family::BesselJ||family==Family::BesselI) {
        besselOrderSeries(result.value,family,nu,z,1,order+1,bits);
    } else {
        const bool integer=acb_is_int(nu);
        const auto length=order+(integer?2:1);
        const auto baseFamily=family==Family::BesselY?Family::BesselJ:Family::BesselI;
        ComplexBall negative,pi,constant;
        Series exponent,positive,opposite,sine,cosine,numerator;
        acb_neg(negative.value,nu);
        besselOrderSeries(positive.value,baseFamily,nu,z,1,length,bits);
        besselOrderSeries(opposite.value,baseFamily,negative.value,z,-1,length,bits);
        jet(exponent.value,nu,1);
        acb_poly_sin_cos_pi_series(sine.value,cosine.value,exponent.value,length,bits);
        if(family==Family::BesselY) {
            acb_poly_mullow(numerator.value,cosine.value,positive.value,length,bits);
            acb_poly_sub(numerator.value,numerator.value,opposite.value,bits);
        } else {
            acb_poly_sub(numerator.value,opposite.value,positive.value,bits);
        }
        if(integer) {
            // J_{-n}=(-1)^n J_n and I_{-n}=I_n remove the exact zero.
            acb_poly_get_coeff_acb(constant.value,numerator.value,0);
            if(!acb_contains_zero(constant.value)) {
                acb_indeterminate(value);
                return;
            }
            acb_poly_shift_right(numerator.value,numerator.value,1);
            acb_poly_shift_right(sine.value,sine.value,1);
        }
        acb_poly_div_series(result.value,numerator.value,sine.value,order+1,bits);
        if(family==Family::BesselK) {
            acb_const_pi(pi.value,bits);
            acb_mul_2exp_si(pi.value,pi.value,-1);
            acb_poly_scalar_mul(result.value,result.value,pi.value,bits);
        }
    }
    acb_poly_get_coeff_acb(value,result.value,order);
}

void hypergeometricJet(acb_t value,const Function& function,acb_srcptr z,const ComplexBall (&parameter)[3],
                       slong which,slong order,bool regularized,slong bits) {
    const auto count=function.parameters;
    const auto upperCount=count-1;
    Series argument,image;
    acb_poly_struct upper[2],lower[2];
    for(auto& item:upper) acb_poly_init(&item);
    for(auto& item:lower) acb_poly_init(&item);
    jet(argument.value,z,which==0);
    for(std::size_t i=0;i<upperCount;++i)
        jet(&upper[i],parameter[i].value,which==static_cast<slong>(i+1));
    jet(&lower[0],parameter[upperCount].value,which==static_cast<slong>(count));
    acb_poly_one(&lower[1]);
    acb_hypgeom_pfq_series_direct(image.value,upper,static_cast<slong>(upperCount),
        lower,2,argument.value,regularized,-1,order+1,bits);
    acb_poly_get_coeff_acb(value,image.value,order);
    for(auto& item:upper) acb_poly_clear(&item);
    for(auto& item:lower) acb_poly_clear(&item);
}

void hypergeometricArgumentDerivative(acb_t value,const Function& function,acb_srcptr z,
    const ComplexBall (&parameter)[3],slong order,bool regularized,slong bits) {
    // For regularized F, the lower rising factorial is absorbed by Gamma.
    const auto upperCount=function.parameters-1;
    ComplexBall shifted[3],coefficient,factor;
    acb_one(coefficient.value);
    for(std::size_t i=0;i<function.parameters;++i) {
        acb_add_si(shifted[i].value,parameter[i].value,order,bits);
        if(i<upperCount||!regularized) {
            acb_rising_ui(factor.value,parameter[i].value,static_cast<ulong>(order),bits);
            if(i<upperCount) acb_mul(coefficient.value,coefficient.value,factor.value,bits);
            else acb_div(coefficient.value,coefficient.value,factor.value,bits);
        }
    }
    if(function.family==Family::Hyper0F1)
        acb_hypgeom_0f1(value,shifted[0].value,z,regularized,bits);
    else if(function.family==Family::Hyper1F1)
        acb_hypgeom_1f1(value,shifted[0].value,shifted[1].value,z,regularized,bits);
    else acb_hypgeom_2f1(value,shifted[0].value,shifted[1].value,shifted[2].value,z,regularized,bits);
    acb_mul(value,coefficient.value,value,bits);
}

const char* domainDiagnostic(const Function& function,acb_srcptr z,const ComplexBall (&parameter)[3],
                             bool varyingParameters,bool regularized,slong bits) {
    const auto family=function.family;
    if(!inResourceBox(z)) return "Argument coordinates must lie strictly between -64 and 64.";
    for(std::size_t i=0;i<function.parameters;++i)
        if(!inResourceBox(parameter[i].value)) return "Parameter coordinates must lie strictly between -64 and 64.";
    const bool bessel=family==Family::BesselJ||family==Family::BesselY||
        family==Family::BesselI||family==Family::BesselK;
    const auto nu=parameter[0].value;
    const bool integerOrder=acb_is_int(nu);
    const bool entireBessel=bessel&&(family==Family::BesselJ||family==Family::BesselI)&&
        integerOrder&&!varyingParameters;
    if(((bessel&&!entireBessel)||family==Family::LogGamma||family==Family::TricomiU)&&!negativeRayClear(z))
        return "The rectangle cannot be certified to avoid the nonpositive-real principal cut.";
    if((family==Family::Hyper2F1||family==Family::Dilogarithm)&&!positiveRayClear(z))
        return "The rectangle cannot be certified to avoid the principal real cut from one to infinity.";
    if((family==Family::Gamma||family==Family::Digamma)&&gammaPole(z))
        return "The argument rectangle may contain a nonpositive integer pole.";
    if((family==Family::Zeta||family==Family::HurwitzZeta)&&includesRealInteger(z,1))
        return "The zeta argument rectangle may contain the pole at one.";
    if(family==Family::HurwitzZeta&&!negativeRayClear(nu))
        return "The Hurwitz zeta parameter must avoid the nonpositive-real principal cut.";
    if(function.regularizable&&!regularized&&gammaPole(parameter[function.parameters-1].value))
        return "An ordinary hypergeometric lower parameter may contain a nonpositive integer pole.";
    if(family==Family::Hyper2F1&&varyingParameters) {
        Ball size,limit;
        acb_abs(size.value,z,bits);
        arb_set_si(limit.value,7);
        arb_mul_2exp_si(limit.value,limit.value,-3);
        if(!arb_lt(size.value,limit.value))
            return "Direct Gauss parameter differentiation requires the whole argument box to satisfy |z| < 7/8.";
    }
    return nullptr;
}

const char* evaluate(const Function& function,acb_t value,acb_srcptr z,const ComplexBall (&parameter)[3],
                     slong which,slong order,bool regularized,slong bits) {
    if(const auto* diagnostic=domainDiagnostic(function,z,parameter,which!=0,regularized,bits)) return diagnostic;
    const auto family=function.family;
    const bool bessel=family==Family::BesselJ||family==Family::BesselY||
        family==Family::BesselI||family==Family::BesselK;
    const auto nu=parameter[0].value;

    if(function.regularizable) {
        if(which==0) hypergeometricArgumentDerivative(value,function,z,parameter,order,regularized,bits);
        else hypergeometricJet(value,function,z,parameter,which,order,regularized,bits);
    } else if(bessel) {
        const Bessel apply=family==Family::BesselJ?acb_hypgeom_bessel_j:
            family==Family::BesselY?acb_hypgeom_bessel_y:
            family==Family::BesselI?acb_hypgeom_bessel_i:acb_hypgeom_bessel_k;
        if(which==0) besselArgumentDerivative(value,apply,family,nu,z,order,bits);
        else besselOrderDerivative(value,family,nu,z,order,bits);
    } else if(family==Family::Dilogarithm) {
        if(order==0) acb_hypgeom_dilog(value,z,bits);
        else {
            // Li_2'(z)=2F1(1,1;2;z), including the removable singularity at zero.
            ComplexBall shifted[3];
            acb_one(shifted[0].value);
            acb_one(shifted[1].value);
            acb_set_si(shifted[2].value,2);
            hypergeometricArgumentDerivative(value,{"hypergeometric_2f1",Family::Hyper2F1,3,true},
                                             z,shifted,order-1,false,bits);
            return nullptr;
        }
    } else {
        Series argument,image,other;
        jet(argument.value,z,which==0&&order>0);
        switch(family) {
        case Family::Gamma: acb_poly_gamma_series(image.value,argument.value,order+1,bits); break;
        case Family::ReciprocalGamma: acb_poly_rgamma_series(image.value,argument.value,order+1,bits); break;
        case Family::LogGamma: acb_poly_lgamma_series(image.value,argument.value,order+1,bits); break;
        case Family::Digamma: acb_poly_digamma_series(image.value,argument.value,order+1,bits); break;
        case Family::Erf: acb_hypgeom_erf_series(image.value,argument.value,order+1,bits); break;
        case Family::Erfc: acb_hypgeom_erfc_series(image.value,argument.value,order+1,bits); break;
        case Family::SinPi: acb_poly_sin_pi_series(image.value,argument.value,order+1,bits); break;
        case Family::CosPi: acb_poly_cos_pi_series(image.value,argument.value,order+1,bits); break;
        case Family::SincPi: acb_poly_sinc_pi_series(image.value,argument.value,order+1,bits); break;
        case Family::Erfi: acb_hypgeom_erfi_series(image.value,argument.value,order+1,bits); break;
        case Family::FresnelS: case Family::FresnelC:
            if(family==Family::FresnelS)
                acb_hypgeom_fresnel_series(image.value,other.value,argument.value,1,order+1,bits);
            else acb_hypgeom_fresnel_series(other.value,image.value,argument.value,1,order+1,bits);
            break;
        case Family::AiryAi: case Family::AiryBi:
            if(family==Family::AiryAi)
                acb_hypgeom_airy_series(image.value,nullptr,other.value,nullptr,argument.value,order+1,bits);
            else acb_hypgeom_airy_series(other.value,nullptr,image.value,nullptr,argument.value,order+1,bits);
            break;
        case Family::Zeta: case Family::HurwitzZeta: {
            ComplexBall a,factor,shifted;
            if(family==Family::Zeta) acb_one(a.value);
            else acb_set(a.value,nu);
            if(which==0) acb_poly_zeta_series(image.value,argument.value,a.value,0,order+1,bits);
            else {
                acb_add_si(shifted.value,z,order,bits);
                if(includesRealInteger(z,1-order)) {
                    // Separate the unit residue and cancel the last factor in
                    // (s)_m so the parameter derivative crosses s=1-m safely.
                    acb_poly_set_acb(argument.value,shifted.value);
                    acb_poly_zeta_series(image.value,argument.value,a.value,1,1,bits);
                    acb_poly_get_coeff_acb(value,image.value,0);
                    acb_sub_si(shifted.value,shifted.value,1,bits);
                    acb_mul(value,value,shifted.value,bits);
                    acb_add_si(value,value,1,bits);
                    acb_rising_ui(factor.value,z,static_cast<ulong>(order-1),bits);
                } else {
                    acb_hurwitz_zeta(value,shifted.value,a.value,bits);
                    acb_rising_ui(factor.value,z,static_cast<ulong>(order),bits);
                }
                acb_mul(value,value,factor.value,bits);
                if(order%2!=0) acb_neg(value,value);
                return nullptr;
            }
            break;
        }
        case Family::TricomiU: {
            if(which==0) {
                ComplexBall a,b,factor;
                acb_add_si(a.value,parameter[0].value,order,bits);
                acb_add_si(b.value,parameter[1].value,order,bits);
                acb_hypgeom_u(value,a.value,b.value,z,bits);
                acb_rising_ui(factor.value,parameter[0].value,static_cast<ulong>(order),bits);
                acb_mul(value,value,factor.value,bits);
                if(order%2!=0) acb_neg(value,value);
                return nullptr;
            }
            Series a,b;
            jet(a.value,parameter[0].value,which==1);
            jet(b.value,parameter[1].value,which==2);
            acb_hypgeom_u_1f1_series(image.value,a.value,b.value,argument.value,order+1,bits);
            break;
        }
        default: return "This special-function derivative is unsupported.";
        }
        acb_poly_get_coeff_acb(value,image.value,order);
    }
    if(which!=0||(!bessel&&!function.regularizable)) {
        // Formal jets contain the derivative divided by order factorial.
        for(slong factor=2;factor<=order;++factor) acb_mul_si(value,value,factor,bits);
    }
    return nullptr;
}


slong binomial(slong n,slong k) {
    slong result=1;
    for(slong i=0;i<k;++i) result=result*(n-i)/(i+1);
    return result;
}

void restoreFactorial(acb_t value,slong order,slong bits) {
    for(slong k=2;k<=order;++k) acb_mul_si(value,value,k,bits);
}

// Applying finite differences of the declared multi-order to the homogeneous
// directional Taylor coefficient kills every other monomial of that degree.
// This is exact coefficient extraction, with no finite-difference step size.
void polarizedJet(ScalarContext& context,acb_t value,const Function& function,acb_srcptr z,
                  const ComplexBall (&parameter)[3],const std::vector<slong>& derivatives,
                  slong order,bool regularized,slong bits) {
    const auto directional=[&](acb_t coefficient,const std::vector<slong>& slopes) {
        Series argument,image;
        jet(argument.value,z,slopes[0]);
        if(function.family==Family::TricomiU) {
            Series a,b;
            jet(a.value,parameter[0].value,slopes[1]);
            jet(b.value,parameter[1].value,slopes[2]);
            acb_hypgeom_u_1f1_series(image.value,a.value,b.value,argument.value,order+1,bits);
        } else {
            acb_poly_struct upper[2],lower[2];
            for(auto& item:upper) acb_poly_init(&item);
            for(auto& item:lower) acb_poly_init(&item);
            const auto upperCount=function.parameters-1;
            for(std::size_t i=0;i<upperCount;++i) jet(&upper[i],parameter[i].value,slopes[i+1]);
            jet(&lower[0],parameter[upperCount].value,slopes[function.parameters]);
            acb_poly_one(&lower[1]);
            acb_hypgeom_pfq_series_direct(image.value,upper,static_cast<slong>(upperCount),
                lower,2,argument.value,regularized,-1,order+1,bits);
            for(auto& item:upper) acb_poly_clear(&item);
            for(auto& item:lower) acb_poly_clear(&item);
        }
        acb_poly_get_coeff_acb(coefficient,image.value,order);
    };
    std::vector<slong> slopes(derivatives.size());
    ComplexBall coefficient;
    acb_zero(value);
    const auto accumulate=[&](const auto& self,std::size_t axis,slong weight,bool nonzero) -> void {
        if(axis==slopes.size()) {
            if(!nonzero) return;
            context.tick(static_cast<std::size_t>(bits)*(1+static_cast<std::size_t>(order)));
            directional(coefficient.value,slopes);
            acb_mul_si(coefficient.value,coefficient.value,weight,bits);
            acb_add(value,value,coefficient.value,bits);
            return;
        }
        const auto exponent=derivatives[axis];
        for(slong point=0;point<=exponent;++point) {
            slopes[axis]=point;
            const auto signedFactor=((exponent-point)%2==0?1:-1)*binomial(exponent,point);
            self(self,axis+1,weight*signedFactor,nonzero||point!=0);
        }
    };
    accumulate(accumulate,0,1,false);
}

void hurwitzMixed(acb_t value,acb_srcptr s,acb_srcptr a,slong zOrder,slong aOrder,slong bits) {
    // The m-th shift derivative is (-1)^m (s)_m zeta(s+m,a).
    // At the shifted pole, isolate the residue and cancel its exact factor
    // before taking the argument Taylor coefficient.
    const bool removable=includesRealInteger(s,1-aOrder);
    const auto length=zOrder+1;
    ComplexBall shifted,baseCenter;
    Series argument,factor,image,product;
    acb_add_si(shifted.value,s,aOrder,bits);
    jet(argument.value,shifted.value,1);
    acb_poly_zeta_series(image.value,argument.value,a,removable,length,bits);
    if(removable) {
        acb_sub_si(shifted.value,shifted.value,1,bits);
        jet(argument.value,shifted.value,1);
        acb_poly_mullow(product.value,image.value,argument.value,length,bits);
        acb_poly_add_si(image.value,product.value,1,bits);
    }
    acb_poly_one(factor.value);
    for(slong k=0;k<aOrder-(removable?1:0);++k) {
        acb_add_si(baseCenter.value,s,k,bits);
        jet(argument.value,baseCenter.value,1);
        acb_poly_mullow(factor.value,factor.value,argument.value,length,bits);
    }
    acb_poly_mullow(product.value,factor.value,image.value,length,bits);
    acb_poly_get_coeff_acb(value,product.value,zOrder);
    if(aOrder%2!=0) acb_neg(value,value);
    restoreFactorial(value,zOrder,bits);
}

void besselMixed(acb_t value,Family family,acb_srcptr nu,acb_srcptr z,
                 slong zOrder,slong nuOrder,slong bits) {
    ComplexBall shifted,term;
    acb_zero(value);
    for(slong k=0;k<=zOrder;++k) {
        acb_add_si(shifted.value,nu,-zOrder+2*k,bits);
        besselOrderDerivative(term.value,family,shifted.value,z,nuOrder,bits);
        const bool negative=family==Family::BesselK?zOrder%2!=0:
            (family==Family::BesselJ||family==Family::BesselY)&&k%2!=0;
        const auto coefficient=(negative?-1:1)*binomial(zOrder,k);
        acb_mul_si(term.value,term.value,coefficient,bits);
        acb_add(value,value,term.value,bits);
    }
    acb_mul_2exp_si(value,value,-zOrder);
    restoreFactorial(value,nuOrder,bits);
}

const char* evaluateMixed(ScalarContext& context,const Function& function,acb_t value,acb_srcptr z,
                          const ComplexBall (&parameter)[3],const std::vector<slong>& derivatives,
                          slong order,bool regularized,slong bits) {
    if(const auto* diagnostic=domainDiagnostic(function,z,parameter,true,regularized,bits)) return diagnostic;
    if(function.regularizable||function.family==Family::TricomiU)
        polarizedJet(context,value,function,z,parameter,derivatives,order,regularized,bits);
    else if(function.family==Family::HurwitzZeta)
        hurwitzMixed(value,z,parameter[0].value,derivatives[0],derivatives[1],bits);
    else if(function.family==Family::BesselJ||function.family==Family::BesselI||
            function.family==Family::BesselY||function.family==Family::BesselK)
        besselMixed(value,function.family,parameter[0].value,z,derivatives[0],derivatives[1],bits);
    else return "Mixed derivatives for this family are outside the certified implementation.";
    return nullptr;
}

std::vector<slong> readMultiIndex(ScalarContext& context,const Json& request,std::size_t count) {
    const auto& input=request.at("derivatives");
    if(!input.is_array()||input.size()!=count||request.contains("order")||request.contains("parameter"))
        throw Error(1,"Give one exact derivative order for the argument and for each parameter. Omit order and parameter.");
    std::vector<slong> orders;
    slong total=0;
    for(const auto& source:input) {
        Rational entry;
        readRational(context,source,entry.value,64);
        if(!fmpz_is_one(fmpq_denref(entry.value))||fmpq_cmp_si(entry.value,0)<0||fmpq_cmp_si(entry.value,8)>0)
            throw Error(1,"Each derivative multi-index entry must be an integer from 0 to 8.");
        orders.push_back(fmpz_get_si(fmpq_numref(entry.value)));
        total+=orders.back();
    }
    if(total>8) throw Error(1,"The derivative multi-index must have total order at most eight.");
    return orders;
}



void scaledErfcAsymptotic(acb_t value,acb_srcptr z,slong terms,slong bits) {
    Ball pi,denominator,ratio,term,sum,next;
    arb_const_pi(pi.value,bits);
    arb_sqrt(denominator.value,pi.value,bits);
    arb_mul(denominator.value,denominator.value,acb_realref(z),bits);
    arb_mul(ratio.value,acb_realref(z),acb_realref(z),bits);
    arb_mul_2exp_si(ratio.value,ratio.value,1);
    arb_inv(ratio.value,ratio.value,bits);
    arb_one(term.value);
    arb_zero(sum.value);
    for(slong k=0;k<terms;++k) {
        arb_add(sum.value,sum.value,term.value,bits);
        arb_mul(term.value,term.value,ratio.value,bits);
        arb_mul_si(term.value,term.value,-(2*k+1),bits);
    }
    // Global Taylor remainder for exp(-u), u>=0, is between zero
    // and the first omitted term. Integrating gives the same bracket.
    arb_add(next.value,sum.value,term.value,bits);
    arb_union(sum.value,sum.value,next.value,bits);
    arb_div(acb_realref(value),sum.value,denominator.value,bits);
    arb_zero(acb_imagref(value));
}

Json enclose(ScalarContext& context,const Json& request) {
    const auto name=request.value("function",std::string{});
    const auto function=std::find_if(std::begin(functions),std::end(functions),
        [&](const Function& item){return item.name==name;});
    if(function==std::end(functions)) throw Error(1,"Unknown special-function enclosure. See Help for function names.");
    const auto bits=request.value("bits",128L);
    auto order=request.value("order",0L);
    auto which=request.value("parameter",0L);
    std::vector<slong> derivatives;
    bool mixed=false;
    if(request.contains("derivatives")) {
        derivatives=readMultiIndex(context,request,function->parameters+1);
        order=0;
        for(std::size_t i=0;i<derivatives.size();++i) if(derivatives[i]) {
            mixed=mixed||order!=0;
            order+=derivatives[i];
            which=static_cast<slong>(i);
        }
    }
    const auto regularized=request.value("regularized",0);
    const bool asymptotic=function->family==Family::ErfcxAsymptotic;
    const auto terms=request.value("terms",12L);
    if((request.contains("terms")&&!asymptotic)||(asymptotic&&(terms<1||terms>64||order!=0)))
        throw Error(1,"Use 1..64 terms for the positive-real scaled erfc asymptotic value.");
    const auto parameters=request.value("parameters",Json::array());
    if(bits<32||bits>2048||order<0||order>8||which<0||which>static_cast<slong>(function->parameters)||
       (order==0&&which!=0)||(regularized!=0&&(regularized!=1||!function->regularizable))||
       !parameters.is_array()||parameters.size()!=function->parameters*4||
       request.value("rows",0)!=2||request.value("columns",0)!=2||context.approximate()||context.complex())
        throw Error(1,"Use one exact 2 by 2 argument box, the specified parameter boxes, 32 to 2048 bits and derivative order 0 to 8.");
    ComplexBall z,image,parameter[3];
    readComplexBox(context,request.at("entries"),z.value,bits);
    for(std::size_t i=0;i<function->parameters;++i) {
        const auto first=parameters.begin()+static_cast<Json::difference_type>(4*i);
        readComplexBox(context,Json(first,first+4),parameter[i].value,bits);
    }
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"Special-function enclosure inputs require unconditional exact rational endpoints.");
    context.tick(256+static_cast<std::size_t>(bits)*(1+static_cast<std::size_t>(order)));
    auto result=base("rigorous_enclosure","partial");
    result["coefficient_domain"]="complex_rectangular_enclosure";
    result["function"]=name;
    result["working_precision_bits"]=bits;
    result["derivative_order"]=order;
    result["derivative_parameter"]=mixed?-1:which;
    if(!derivatives.empty()) result["derivative_multi_index"]=derivatives;
    result["regularized"]=regularized;
    const bool wholeRealOrder=!mixed&&which==0&&function->parameters==1&&acb_is_int(parameter[0].value);
    const auto family=function->family;
    result["branch"]=(family==Family::Hyper2F1||family==Family::Dilogarithm||family==Family::LogGamma||
        family==Family::TricomiU||family==Family::HurwitzZeta||family==Family::BesselY||family==Family::BesselK||
        ((family==Family::BesselJ||family==Family::BesselI)&&!wholeRealOrder))?"principal":"none";
    result["method"]=mixed?"FLINT ACB mixed analytic derivatives":"FLINT ACB function and formal derivative enclosures";
    result["input"]=request;
    const char* diagnostic=nullptr;
    if(asymptotic) {
        if(!arb_is_zero(acb_imagref(z.value))||!arb_is_positive(acb_realref(z.value)))
            diagnostic="The scaled erfc asymptotic enclosure requires a positive real interval.";
        else scaledErfcAsymptotic(image.value,z.value,terms,bits);
        result["method"]="Laplace integral and signed first-omitted-term bound";
        result["asymptotic_terms"]=terms;
    } else {
        diagnostic=mixed?evaluateMixed(context,*function,image.value,z.value,parameter,derivatives,order,regularized!=0,bits):
            evaluate(*function,image.value,z.value,parameter,which,order,regularized!=0,bits);
    }
    context.tick(256);
    if(diagnostic||!acb_is_finite(image.value)) {
        result["execution"]="partial";
        result["outcome"]="inconclusive";
        result["evidence"]="unchecked";
        result["diagnostic"]=diagnostic?diagnostic:"The provider did not produce a finite enclosure at this precision.";
        return result;
    }
    auto bounds=Json::array();
    auto entries=Json::array();
    Endpoint lower,upper;
    for(const auto axis:{acb_realref(image.value),acb_imagref(image.value)}) {
        arb_get_interval_arf(lower.value,upper.value,axis,bits);
        bounds.push_back(Json::array({dyadic(lower),dyadic(upper)}));
        entries.push_back(exactEndpoint(context,lower.value));
        entries.push_back(exactEndpoint(context,upper.value));
    }
    result["coverage"]="complete_for_declared_scope";
    result["verification"]="interval_certified";
    result["evidence"]="interval_certified";
    result["outcome"]="enclosed";
    result["value"]={{"kind","complex_ball"},{"bounds",bounds}};
    result["bounds"]=std::move(bounds);
    result["entries"]=std::move(entries);
    result["rows"]=2;
    result["columns"]=2;
    result["conditions"]=Json::array();
    const auto digits=std::min<slong>(36,bits/3);
    result["text"]="Certified "+name+" rectangle\nReal: "+
        flintText(arb_get_str(acb_realref(image.value),digits,0))+"\nImaginary: "+
        flintText(arb_get_str(acb_imagref(image.value),digits,0));
    return result;
}

} // namespace special_function
