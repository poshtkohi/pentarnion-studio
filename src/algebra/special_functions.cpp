#include "special_functions.hpp"
#include "scalar_elementary.hpp"

#include <cmath>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <string>
#include <utility>

#ifdef PENTA_SPECIAL_HAVE_FLINT
#include <flint/acb.h>
#include <flint/acb_elliptic.h>
#include <flint/acb_hypgeom.h>
#include <flint/acb_modular.h>
#include <flint/acb_poly.h>
#else
#include <boost/math/special_functions/airy.hpp>
#include <boost/math/special_functions/bessel.hpp>
#include <boost/math/special_functions/beta.hpp>
#include <boost/math/special_functions/digamma.hpp>
#include <boost/math/special_functions/ellint_1.hpp>
#include <boost/math/special_functions/ellint_2.hpp>
#include <boost/math/special_functions/gamma.hpp>
#include <boost/math/special_functions/jacobi_elliptic.hpp>
#include <boost/math/special_functions/trigamma.hpp>
#include <boost/math/special_functions/zeta.hpp>
#endif

namespace penta::algebra::special_math {
namespace {
using C = std::complex<double>;
using enum Function;

[[noreturn]] void invalid(std::string_view name, std::string_view message) {
    throw std::domain_error(std::string(name) + ": " + std::string(message));
}
void require(bool condition, std::string_view name, std::string_view message) {
    if (!condition) invalid(name, message);
}
bool finite(C z) { return std::isfinite(z.real()) && std::isfinite(z.imag()); }
bool integer(double x) { return std::trunc(x) == x; }
bool nonpositiveInteger(double x) { return x <= 0 && integer(x); }
bool polynomial(Function f) {
    return f == Legendre || f == ChebyshevT || f == ChebyshevU || f == Hermite || f == Laguerre;
}

const Descriptor& checkedCall(std::string_view name, C z, std::span<const double> p, bool differentiated) {
    const auto* f = find(name);
    require(f != nullptr, name, "unknown special function.");
    require(p.size() == f->parameters, name, "wrong number of real parameters.");
    require(finite(z), name, "argument must be finite.");
    for (const auto parameter : p)
        require(std::isfinite(parameter), name, "parameters must be finite.");
    const auto real = z.imag() == 0;
    const auto x = z.real();
    if (polynomial(f->operation)) {
        require(p[0] >= 0 && p[0] <= 10000 && integer(p[0]),
                name, "polynomial degree must be an integer from 0 to 10000.");
    }
    switch (f->operation) {
    case Gamma: case Digamma:
        require(!real || !nonpositiveInteger(x), name, "argument is a nonpositive integer pole.");
        break;
    case LogGamma: case TricomiU: case BesselY: case BesselK:
        require(!real || x > 0, name, "argument lies on the nonpositive real principal branch cut.");
        break;
    case BesselJ: case BesselI:
        require(!real || x > 0 || integer(p[0]), name, "noninteger order requires avoiding the nonpositive real cut.");
        break;
    case Zeta: case HurwitzZeta:
        require(!real || x != 1, name, "argument is the pole at 1.");
        if (f->operation == HurwitzZeta) require(p[0] > 0, name, "Hurwitz shift must be positive.");
        break;
    case Hyper0F1: case Hyper1F1: case Hyper2F1:
        require(!nonpositiveInteger(p.back()), name, "lower hypergeometric parameter is a nonpositive integer.");
        if (f->operation == Hyper2F1)
            require(!real || x < 1, name, "argument lies on the Gauss principal branch cut.");
        break;
    case Dilog:
        require(!real || (differentiated ? x < 1 : x <= 1), name, "argument lies on the principal branch cut.");
        break;
    case Beta: case GammaP: case GammaQ:
        require(p[0] > 0, name, "shape parameter must be positive.");
        if (f->operation != Beta) {
            require(!real || x >= 0, name, "argument lies on the incomplete gamma principal branch cut.");
            if (differentiated) require(!real || x != 0 || p[0] >= 1,
                    name, "the derivative at zero is singular for shape < 1.");
        }
        break;
    case BetaI:
        require(p[0] > 0 && p[1] > 0, name, "both beta shape parameters must be positive.");
        require(!real || (x >= 0 && x <= 1), name, "argument lies outside the real interval [0,1] on a branch cut.");
        if(differentiated && real) {
            require(x != 0 || p[0] >= 1, name, "the derivative at zero is singular for a < 1.");
            require(x != 1 || p[1] >= 1, name, "the derivative at one is singular for b < 1.");
        }
        break;
    case EllipticK: case EllipticE:
        require(!real || (f->operation == EllipticE && !differentiated ? x <= 1 : x < 1),
                name, "argument lies on the elliptic integral principal cut.");
        break;
    case EllipticF: case EllipticEInc: case JacobiSn: case JacobiCn: case JacobiDn:
        require(p[0] >= 0 && p[0] <= 1, name, "elliptic parameter m must be in [0,1].");
        break;
    default: break;
    }
    return *f;
}

C checkedResult(C z, std::string_view name) {
    if (!finite(z)) throw std::overflow_error(std::string(name) + ": result is non-finite or not representable.");
    return z;
}

// The polynomial families have a direct recurrence, available even without a
// special-function provider. Carry the exact analytic first derivative along
// with the recurrence so endpoint evaluations introduce no singular division.
std::pair<C,C> polynomialValue(Function f, unsigned degree, C z) {
    C previous = 1, previousDerivative = 0;
    if (degree == 0) return {previous,previousDerivative};
    C value = z, d = 1;
    if (f == ChebyshevU || f == Hermite) { value *= 2; d *= 2; }
    if (f == Laguerre) { value = 1.0-z; d = -1; }
    for (unsigned i = 1; i < degree; ++i) {
        const auto n = static_cast<double>(i);
        double az = 2, a0 = 0, b = -1, divisor = 1;
        if (f == Legendre) { az=2*n+1; b=-n; divisor=n+1; }
        if (f == Hermite) b=-2*n;
        if (f == Laguerre) { az=-1; a0=2*n+1; b=-n; divisor=n+1; }
        const C coefficient=az*z+a0;
        const auto next=(coefficient*value+b*previous)/divisor;
        const auto dn=(az*value+coefficient*d+b*previousDerivative)/divisor;
        previous=value; previousDerivative=d; value=next; d=dn;
    }
    return {value,d};
}

#ifdef PENTA_SPECIAL_HAVE_FLINT
struct Ball {
    acb_t value;
    Ball() { acb_init(value); }
    ~Ball() { acb_clear(value); }
    Ball(const Ball&) = delete;
    Ball& operator=(const Ball&) = delete;
};
struct Poly {
    acb_poly_t value;
    Poly() { acb_poly_init(value); }
    ~Poly() { acb_poly_clear(value); }
    Poly(const Poly&) = delete;
    Poly& operator=(const Poly&) = delete;
};

// For 0<m<1, Jacobi's theta representation takes the real period K(m)
// and tau=i*K(1-m)/K(m). ACB's theta accepts the normalized z=u/(2K(m)).
void jacobi(acb_t result, Function f, acb_srcptr z, acb_srcptr m, slong bits) {
    if (acb_is_zero(m)) {
        if (f == JacobiSn) acb_sin(result,z,bits);
        else if (f == JacobiCn) acb_cos(result,z,bits);
        else acb_one(result);
        return;
    }
    if (acb_is_one(m)) {
        if (f == JacobiSn) acb_tanh(result,z,bits);
        else acb_sech(result,z,bits);
        return;
    }
    Ball k,kp,tau,u,zero,oneMinusM;
    acb_elliptic_k(k.value,m,bits);
    acb_neg(oneMinusM.value,m);
    acb_add_ui(oneMinusM.value,oneMinusM.value,1,bits);
    acb_elliptic_k(kp.value,oneMinusM.value,bits);
    acb_div(tau.value,kp.value,k.value,bits);
    acb_mul_onei(tau.value,tau.value);
    acb_div(u.value,z,k.value,bits);
    acb_mul_2exp_si(u.value,u.value,-1);
    Ball t1,t2,t3,t4,t10,t20,t30,t40;
    acb_modular_theta(t1.value,t2.value,t3.value,t4.value,u.value,tau.value,bits);
    acb_modular_theta(t10.value,t20.value,t30.value,t40.value,zero.value,tau.value,bits);
    if (f == JacobiSn) {
        acb_mul(result,t30.value,t1.value,bits);
        acb_div(result,result,t20.value,bits);
    } else if (f == JacobiCn) {
        acb_mul(result,t40.value,t2.value,bits);
        acb_div(result,result,t20.value,bits);
    } else {
        acb_mul(result,t40.value,t3.value,bits);
        acb_div(result,result,t30.value,bits);
    }
    acb_div(result,result,t4.value,bits);
}

slong smallPositiveInteger(acb_srcptr a) {
    if (!acb_is_int(a)||acb_is_zero(a)) return 0;
    fmpz_t n;
    fmpz_init(n);
    arf_get_fmpz(n,arb_midref(acb_realref(a)),ARF_RND_NEAR);
    const auto value=fmpz_fits_si(n)?fmpz_get_si(n):0;
    fmpz_clear(n);
    return value > 0 && value <= 10000 ? value : 0;
}

void beta(acb_t result, acb_srcptr a, acb_srcptr z, slong bits) {
    Ball first,second,combined;
    acb_gamma(first.value,a,bits);
    // The Gamma-ratio formula can contain poles which cancel, e.g. when a
    // is a positive integer. Evaluate that finite rational product directly.
    if (const auto n=smallPositiveInteger(a); n>0) {
        acb_rising_ui(second.value,z,static_cast<ulong>(n),bits);
        acb_div(result,first.value,second.value,bits);
        return;
    }
    acb_gamma(second.value,z,bits);
    acb_add(combined.value,a,z,bits);
    acb_rgamma(combined.value,combined.value,bits);
    acb_mul(result,first.value,second.value,bits);
    acb_mul(result,result,combined.value,bits);
}

void point(acb_t result, Function f, acb_srcptr z, acb_srcptr a,
           acb_srcptr b, acb_srcptr c, slong bits) {
    Ball other;
    switch (f) {
    case Gamma: acb_gamma(result,z,bits); break;
    case ReciprocalGamma: acb_rgamma(result,z,bits); break;
    case LogGamma: acb_lgamma(result,z,bits); break;
    case Digamma: acb_digamma(result,z,bits); break;
    case Zeta: acb_zeta(result,z,bits); break;
    case HurwitzZeta: acb_hurwitz_zeta(result,z,a,bits); break;
    case Erf: acb_hypgeom_erf(result,z,bits); break;
    case Erfc: acb_hypgeom_erfc(result,z,bits); break;
    case Erfi: acb_hypgeom_erfi(result,z,bits); break;
    case Erfcx:
        acb_hypgeom_erfc(result,z,bits);
        acb_mul(other.value,z,z,bits); acb_exp(other.value,other.value,bits);
        acb_mul(result,result,other.value,bits);
        break;
    case SinPi: acb_sin_pi(result,z,bits); break;
    case CosPi: acb_cos_pi(result,z,bits); break;
    case SincPi: acb_sinc_pi(result,z,bits); break;
    case FresnelS: acb_hypgeom_fresnel(result,other.value,z,1,bits); break;
    case FresnelC: acb_hypgeom_fresnel(other.value,result,z,1,bits); break;
    case AiryAi: acb_hypgeom_airy(result,nullptr,nullptr,nullptr,z,bits); break;
    case AiryBi: acb_hypgeom_airy(nullptr,nullptr,result,nullptr,z,bits); break;
    case BesselJ: acb_hypgeom_bessel_j(result,a,z,bits); break;
    case BesselY: acb_hypgeom_bessel_y(result,a,z,bits); break;
    case BesselI: acb_hypgeom_bessel_i(result,a,z,bits); break;
    case BesselK: acb_hypgeom_bessel_k(result,a,z,bits); break;
    case Hyper0F1: acb_hypgeom_0f1(result,a,z,0,bits); break;
    case Hyper1F1: acb_hypgeom_1f1(result,a,b,z,0,bits); break;
    case Hyper2F1: acb_hypgeom_2f1(result,a,b,c,z,0,bits); break;
    case TricomiU: acb_hypgeom_u(result,a,b,z,bits); break;
    case Dilog: acb_hypgeom_dilog(result,z,bits); break;
    case Beta: beta(result,a,z,bits); break;
    case GammaP: acb_hypgeom_gamma_lower(result,a,z,1,bits); break;
    case GammaQ: acb_hypgeom_gamma_upper(result,a,z,1,bits); break;
    case BetaI: acb_hypgeom_beta_lower(result,a,b,z,1,bits); break;
    case EllipticK: acb_elliptic_k(result,z,bits); break;
    case EllipticE: acb_elliptic_e(result,z,bits); break;
    case EllipticF: acb_elliptic_f(result,z,a,0,bits); break;
    case EllipticEInc: acb_elliptic_e_inc(result,z,a,0,bits); break;
    case JacobiSn: case JacobiCn: case JacobiDn: jacobi(result,f,z,a,bits); break;
    default: throw std::logic_error("Missing special function provider implementation.");
    }
}

void firstDerivative(acb_t result, Function f, acb_srcptr z, acb_srcptr a,
                     acb_srcptr b, acb_srcptr c, slong bits) {
    Ball p,q,r,t,s,one;
    acb_one(one.value);
    switch (f) {
    case Gamma: case ReciprocalGamma: case LogGamma: case Digamma: case Zeta: case HurwitzZeta:
    case Erf: case Erfc: case Erfi: case SinPi: case CosPi: case SincPi: {
        Poly argument,image;
        acb_poly_set_coeff_acb(argument.value,0,z);
        acb_poly_set_coeff_acb(argument.value,1,one.value);
        switch (f) {
        case Gamma: acb_poly_gamma_series(image.value,argument.value,2,bits); break;
        case ReciprocalGamma: acb_poly_rgamma_series(image.value,argument.value,2,bits); break;
        case LogGamma: acb_poly_lgamma_series(image.value,argument.value,2,bits); break;
        case Digamma: acb_poly_digamma_series(image.value,argument.value,2,bits); break;
        case Zeta: case HurwitzZeta: acb_poly_zeta_series(image.value,argument.value,f==Zeta?one.value:a,0,2,bits); break;
        case Erf: acb_hypgeom_erf_series(image.value,argument.value,2,bits); break;
        case Erfc: acb_hypgeom_erfc_series(image.value,argument.value,2,bits); break;
        case Erfi: acb_hypgeom_erfi_series(image.value,argument.value,2,bits); break;
        case SinPi: acb_poly_sin_pi_series(image.value,argument.value,2,bits); break;
        case CosPi: acb_poly_cos_pi_series(image.value,argument.value,2,bits); break;
        case SincPi: acb_poly_sinc_pi_series(image.value,argument.value,2,bits); break;
        default: break;
        }
        acb_poly_get_coeff_acb(result,image.value,1);
        break;
    }
    case Erfcx:
        point(p.value,f,z,a,b,c,bits); acb_mul(result,z,p.value,bits);
        acb_mul_2exp_si(result,result,1); acb_const_pi(q.value,bits);
        acb_sqrt(q.value,q.value,bits); acb_inv(q.value,q.value,bits);
        acb_mul_2exp_si(q.value,q.value,1); acb_sub(result,result,q.value,bits);
        break;
    case FresnelS: case FresnelC:
        acb_mul(p.value,z,z,bits); acb_mul_2exp_si(p.value,p.value,-1);
        if(f==FresnelS) acb_sin_pi(result,p.value,bits); else acb_cos_pi(result,p.value,bits);
        break;
    case AiryAi: acb_hypgeom_airy(nullptr,result,nullptr,nullptr,z,bits); break;
    case AiryBi: acb_hypgeom_airy(nullptr,nullptr,nullptr,result,z,bits); break;
    case BesselJ: case BesselY: case BesselI: case BesselK:
        acb_sub_ui(p.value,a,1,bits); acb_add_ui(q.value,a,1,bits);
        point(r.value,f,z,p.value,b,c,bits); point(t.value,f,z,q.value,b,c,bits);
        if (f==BesselJ||f==BesselY) acb_sub(result,r.value,t.value,bits);
        else {
            acb_add(result,r.value,t.value,bits);
            if(f==BesselK) acb_neg(result,result);
        }
        acb_mul_2exp_si(result,result,-1);
        break;
    case Hyper0F1: case Hyper1F1: case Hyper2F1: case TricomiU:
        acb_add_ui(p.value,a,1,bits); acb_add_ui(q.value,b,1,bits); acb_add_ui(r.value,c,1,bits);
        point(result,f,z,p.value,q.value,r.value,bits);
        if(f==Hyper0F1) acb_div(result,result,a,bits);
        else if(f==TricomiU) { acb_mul(result,result,a,bits); acb_neg(result,result); }
        else {
            acb_mul(result,result,a,bits);
            if(f==Hyper2F1) { acb_mul(result,result,b,bits); acb_div(result,result,c,bits); }
            else acb_div(result,result,b,bits);
        }
        break;
    case Dilog:
        if(acb_is_zero(z)) acb_one(result);
        else {
            acb_neg(p.value,z); acb_log1p(p.value,p.value,bits);
            acb_div(result,p.value,z,bits); acb_neg(result,result);
        }
        break;
    case Beta:
        beta(result,a,z,bits);
        if (const auto n=smallPositiveInteger(a); n>0) {
            // Differentiate the rational Gamma ratio as a finite product.
            // Digamma subtraction alone loses the removable common poles.
            for(slong j=0;j<n;++j) {
                acb_add_si(p.value,z,j,bits); acb_inv(p.value,p.value,bits);
                acb_add(q.value,q.value,p.value,bits);
            }
            acb_mul(result,result,q.value,bits); acb_neg(result,result);
        } else {
            acb_add(p.value,a,z,bits);
            acb_digamma(p.value,p.value,bits); acb_digamma(q.value,z,bits);
            acb_sub(p.value,q.value,p.value,bits); acb_mul(result,result,p.value,bits);
        }
        break;
    case GammaP: case GammaQ:
        acb_sub_ui(p.value,a,1,bits); acb_pow(p.value,z,p.value,bits);
        acb_neg(q.value,z); acb_exp(q.value,q.value,bits); acb_rgamma(r.value,a,bits);
        acb_mul(result,p.value,q.value,bits); acb_mul(result,result,r.value,bits);
        if(f==GammaQ) acb_neg(result,result);
        break;
    case BetaI:
        acb_sub_ui(p.value,a,1,bits); acb_pow(p.value,z,p.value,bits);
        acb_sub(q.value,one.value,z,bits); acb_sub_ui(r.value,b,1,bits);
        acb_pow(q.value,q.value,r.value,bits); beta(r.value,a,b,bits);
        acb_mul(result,p.value,q.value,bits); acb_div(result,result,r.value,bits);
        break;
    case EllipticK: case EllipticE:
        if(acb_is_zero(z)) {
            acb_const_pi(result,bits); acb_mul_2exp_si(result,result,-3);
            if(f==EllipticE) acb_neg(result,result);
        } else {
            acb_elliptic_k(p.value,z,bits); acb_elliptic_e(q.value,z,bits);
            if(f==EllipticK) {
                acb_sub(r.value,one.value,z,bits); acb_div(q.value,q.value,r.value,bits);
            }
            acb_sub(result,q.value,p.value,bits); acb_div(result,result,z,bits);
            acb_mul_2exp_si(result,result,-1);
        }
        break;
    case EllipticF: case EllipticEInc:
        acb_sin(p.value,z,bits); acb_mul(p.value,p.value,p.value,bits);
        acb_mul(p.value,p.value,a,bits); acb_sub(p.value,one.value,p.value,bits);
        acb_sqrt(result,p.value,bits);
        if(f==EllipticF) acb_inv(result,result,bits);
        break;
    case JacobiSn: case JacobiCn: case JacobiDn:
        if (f==JacobiSn) {
            jacobi(p.value,JacobiCn,z,a,bits); jacobi(q.value,JacobiDn,z,a,bits);
            acb_mul(result,p.value,q.value,bits);
        } else if(f==JacobiCn) {
            jacobi(p.value,JacobiSn,z,a,bits); jacobi(q.value,JacobiDn,z,a,bits);
            acb_mul(result,p.value,q.value,bits); acb_neg(result,result);
        } else {
            jacobi(p.value,JacobiSn,z,a,bits); jacobi(q.value,JacobiCn,z,a,bits);
            acb_mul(result,p.value,q.value,bits); acb_mul(result,result,a,bits);
            acb_neg(result,result);
        }
        break;
    default: throw std::logic_error("Missing special function derivative provider implementation.");
    }
}

// Return a binary64 number only when the interval determines the rounding.
// This is stronger than blindly returning an enclosure midpoint. Refine
// near cancellation or near a rounding boundary instead of guessing.
bool rounded(arb_srcptr enclosure, slong bits, double& value) {
    if (!arb_is_finite(enclosure)) return false;
    arf_t lo,hi;
    arf_init(lo); arf_init(hi);
    arb_get_interval_arf(lo,hi,enclosure,bits+16);
    const double low=arf_get_d(lo,ARF_RND_NEAR), high=arf_get_d(hi,ARF_RND_NEAR);
    arf_clear(lo); arf_clear(hi);
    if (low != high) return false;
    value=low; return true;
}

C backend(const Descriptor& f, C z, std::span<const double> params, bool differentiated) {
    Ball argument,result,parameter[3];
    acb_set_d_d(argument.value,z.real(),z.imag());
    for(std::size_t i=0;i<params.size();++i) acb_set_d(parameter[i].value,params[i]);
    for (slong bits : {96L,192L,384L,768L,1536L,2048L}) {
        if (differentiated)
            firstDerivative(result.value,f.operation,argument.value,parameter[0].value,parameter[1].value,
                            parameter[2].value,bits);
        else
            point(result.value,f.operation,argument.value,parameter[0].value,parameter[1].value,parameter[2].value,bits);
        double real=0,imag=0;
        if (rounded(acb_realref(result.value),bits,real) && rounded(acb_imagref(result.value),bits,imag))
            return checkedResult({real,imag},f.name);
    }
    invalid(f.name,"provider could not resolve a finite binary64 value within 2048 bits of precision.");
}
#else
C sineCosinePi(C z, bool cosine) {
    const double x=std::remainder(z.real(),2.0);
    double sine=0, cos=0;
    if(x==0) cos=1;
    else if(std::abs(x)==1) cos=-1;
    else if(std::abs(x)==0.5) sine=std::copysign(1.0,x);
    else {
        sine=std::sin(std::numbers::pi_v<double>*x);
        cos=std::cos(std::numbers::pi_v<double>*x);
    }
    const long double y=std::numbers::pi_v<long double>*z.imag();
    using scalar_math::detail::complex_error::scaleExponential;
    const long double magnitude=std::abs(y);
    const long double exponent=magnitude-std::numbers::ln2_v<long double>;
    const long double correction=std::exp(-2*magnitude);
    const long double sign=std::copysign(1.0L,y);
    const auto real=cosine?cos:sine, imag=cosine?-sine:cos;
    if(magnitude<=1) return {real*std::cosh(static_cast<double>(y)),imag*std::sinh(static_cast<double>(y))};
    return {static_cast<double>(scaleExponential(real*(1+correction),exponent)),
            static_cast<double>(scaleExponential(imag*sign*(1-correction),exponent))};
}
double reciprocalGamma(double x) {
    if(nonpositiveInteger(x)) return 0;
    int sign=1;
    const auto logarithm=boost::math::lgamma(x,&sign);
    return sign*std::exp(-logarithm);
}
double scaledErfc(double x) {
    if(x<=26) return std::exp(x*x)*std::erfc(x);
    // Positive-real asymptotic; the first omitted term bounds the alternating
    // remainder. The threshold makes convergence rapid at binary64 precision.
    const double inverseSquare=(0.5/x)/x;
    double term=1,sum=1;
    for(int n=1;n<=16;++n) {
        term*=-(2*n-1)*inverseSquare;
        const auto next=sum+term;
        if(next==sum) break;
        sum=next;
    }
    return (sum/std::sqrt(std::numbers::pi_v<double>))/x;
}
C backend(const Descriptor& f, C z, std::span<const double> p, bool differentiated) {
    const double pi=std::numbers::pi_v<double>;
    if(f.operation==Erf||f.operation==Erfc) {
        if(differentiated) return (f.operation==Erf?2.0:-2.0)/std::sqrt(pi)*std::exp(-z*z);
        return scalar_math::evaluateComplex(f.operation==Erf?"erf":"erfc",z);
    }
    if(f.operation==Erfi) {
        if(differentiated) return 2.0/std::sqrt(pi)*std::exp(z*z);
        return C(0,-1)*scalar_math::evaluateComplex("erf",C(0,1)*z);
    }
    if(f.operation==SinPi) return differentiated?pi*sineCosinePi(z,true):sineCosinePi(z,false);
    if(f.operation==CosPi) return differentiated?-pi*sineCosinePi(z,false):sineCosinePi(z,true);
    if(f.operation==SincPi) {
        if(z==C{}) return differentiated?0.0:1.0;
        if(std::abs(z)<1e-4) {
            const C w=pi*z, square=w*w;
            if(differentiated) return pi*w*(-1.0/3.0+square*(1.0/30.0-square/840.0));
            return 1.0+square*(-1.0/6.0+square*(1.0/120.0-square/5040.0));
        }
        if(differentiated) return (pi*z*sineCosinePi(z,true)-sineCosinePi(z,false))/(pi*z*z);
        return sineCosinePi(z,false)/(pi*z);
    }
    if((f.operation==JacobiSn||f.operation==JacobiCn||f.operation==JacobiDn)&&(p[0]==0||p[0]==1)) {
        if(p[0]==0) {
            if(f.operation==JacobiDn) return differentiated?0.0:1.0;
            if(f.operation==JacobiSn) return differentiated?std::cos(z):std::sin(z);
            return differentiated?-std::sin(z):std::cos(z);
        }
        if(f.operation==JacobiSn) {
            if(!differentiated) return std::tanh(z);
            const auto sech=scalar_math::evaluateComplex("sech",z); return sech*sech;
        }
        const auto sech=scalar_math::evaluateComplex("sech",z);
        return differentiated?-sech*std::tanh(z):sech;
    }
    require(z.imag()==0,f.name,"a FLINT-enabled build is needed for this complex function.");
    const double x=z.real();
    namespace bm=boost::math;
    if(differentiated) {
        switch(f.operation) {
        case Gamma: return bm::tgamma(x)*bm::digamma(x);
        case ReciprocalGamma:
            if(nonpositiveInteger(x)) {
                const auto n=-x;
                return std::fmod(n,2.0)==0?bm::tgamma(n+1):-bm::tgamma(n+1);
            }
            return -reciprocalGamma(x)*bm::digamma(x);
        case LogGamma: return bm::digamma(x);
        case Digamma: return bm::trigamma(x);
        case AiryAi: return bm::airy_ai_prime(x);
        case AiryBi: return bm::airy_bi_prime(x);
        case BesselJ: return (bm::cyl_bessel_j(p[0]-1,x)-bm::cyl_bessel_j(p[0]+1,x))/2;
        case BesselY: return (bm::cyl_neumann(p[0]-1,x)-bm::cyl_neumann(p[0]+1,x))/2;
        case BesselI: return (bm::cyl_bessel_i(p[0]-1,x)+bm::cyl_bessel_i(p[0]+1,x))/2;
        case BesselK: return -(bm::cyl_bessel_k(p[0]-1,x)+bm::cyl_bessel_k(p[0]+1,x))/2;
        case Beta: return bm::beta(p[0],x)*(bm::digamma(x)-bm::digamma(p[0]+x));
        case GammaP: return bm::gamma_p_derivative(p[0],x);
        case GammaQ: return -bm::gamma_p_derivative(p[0],x);
        case BetaI: return bm::ibeta_derivative(p[0],p[1],x);
        case Erfcx: return 2*x*scaledErfc(x)-2.0/std::sqrt(pi);
        case EllipticK: case EllipticE: {
            require(x>=0,f.name,"negative real elliptic parameter requires FLINT.");
            if(x==0) return f.operation==EllipticK?pi/8:-pi/8;
            const auto k=bm::ellint_1(std::sqrt(x)), e=bm::ellint_2(std::sqrt(x));
            return f.operation==EllipticK?(e/(1-x)-k)/(2*x):(e-k)/(2*x);
        }
        case EllipticF: case EllipticEInc: {
            const auto sine=std::sin(x), factor=std::sqrt(1-p[0]*sine*sine);
            return f.operation==EllipticF?1/factor:factor;
        }
        case JacobiSn: case JacobiCn: case JacobiDn: {
            double cn,dn;
            const auto sn=bm::jacobi_elliptic(std::sqrt(p[0]),x,&cn,&dn);
            return f.operation==JacobiSn?cn*dn:f.operation==JacobiCn?-sn*dn:-p[0]*sn*cn;
        }
        default: invalid(f.name,"this derivative requires a FLINT-enabled build.");
        }
    }
    switch(f.operation) {
    case Gamma: return bm::tgamma(x);
    case ReciprocalGamma: return reciprocalGamma(x);
    case LogGamma: return bm::lgamma(x);
    case Digamma: return bm::digamma(x);
    case Zeta: return bm::zeta(x);
    case AiryAi: return bm::airy_ai(x);
    case AiryBi: return bm::airy_bi(x);
    case BesselJ: return bm::cyl_bessel_j(p[0],x);
    case BesselY: return bm::cyl_neumann(p[0],x);
    case BesselI: return bm::cyl_bessel_i(p[0],x);
    case BesselK: return bm::cyl_bessel_k(p[0],x);
    case Beta: return bm::beta(p[0],x);
    case GammaP: return bm::gamma_p(p[0],x);
    case GammaQ: return bm::gamma_q(p[0],x);
    case BetaI: return bm::ibeta(p[0],p[1],x);
    case Erfcx: return scaledErfc(x);
    case EllipticK:
        require(x>=0,f.name,"negative real elliptic parameter requires FLINT.");
        return bm::ellint_1(std::sqrt(x));
    case EllipticE:
        require(x>=0,f.name,"negative real elliptic parameter requires FLINT.");
        return bm::ellint_2(std::sqrt(x));
    case EllipticF: return bm::ellint_1(std::sqrt(p[0]),x);
    case EllipticEInc: return bm::ellint_2(std::sqrt(p[0]),x);
    case JacobiSn: case JacobiCn: case JacobiDn: {
        double cn,dn;
        const auto sn=bm::jacobi_elliptic(std::sqrt(p[0]),x,&cn,&dn);
        return f.operation==JacobiSn?sn:f.operation==JacobiCn?cn:dn;
    }
    default: invalid(f.name,"this function requires a FLINT-enabled build.");
    }
}
#endif
} // namespace

C evaluate(std::string_view name, C z, std::span<const double> p) {
    const auto& f=checkedCall(name,z,p,false);
    if (polynomial(f.operation))
        return checkedResult(polynomialValue(f.operation,static_cast<unsigned>(p[0]),z).first,name);
    return checkedResult(backend(f,z,p,false),name);
}

double evaluateReal(std::string_view name, double z, std::span<const double> p) {
    const auto result=evaluate(name,{z,0},p);
    require(result.imag()==0,name,"a real argument has no real result on the supported domain.");
    return result.real();
}

C derivative(std::string_view name, C z, std::span<const double> p) {
    const auto& f=checkedCall(name,z,p,true);
    if (polynomial(f.operation))
        return checkedResult(polynomialValue(f.operation,static_cast<unsigned>(p[0]),z).second,name);
    return checkedResult(backend(f,z,p,true),name);
}

bool hasComplexProvider() noexcept {
#ifdef PENTA_SPECIAL_HAVE_FLINT
    return true;
#else
    return false;
#endif
}
} // namespace penta::algebra::special_math
