#include "linear_ito.hpp"

#include <boost/multiprecision/cpp_bin_float.hpp>

namespace penta::ode::ito::detail {
double analyticalMean(double rate,double offset,double initial,double time) {
    // 113 bits preserve the exact product of two binary64 significands and
    // any cancellation against a binary64 offset. The wide exponent range
    // is independent of the platform's long double format.
    using Wide=boost::multiprecision::cpp_bin_float_quad;
    const Wide a(rate), b(offset), x(initial), t(time);
    const Wide drift=a*x+b;
    if(drift==0)return initial;

    Wide mean;
    if(a==0)mean=x+b*t;
    else {
        const Wide z=a*t;
        const auto reportOverflow=[]() {
            throw Error(ErrorKind::Arithmetic,"The analytical linear Itô mean exceeds binary64 range.");
        };
        // A nonzero a*x+b is at least 2^-2148. Thus its coefficient
        // (a*x+b)/a is at least 2^-3172, while |b/a| is below 2^2098.
        // For z>4096 their difference cannot be finite in binary64.
        if(z>4096)reportOverflow();
        if(z>=-1 && z<=1)mean=x+(drift/a)*expm1(z);
        else if(z>1)mean=(drift/a)*exp(z)-b/a;
        else if(z>=-4096)mean=x*exp(z)+(b/a)*expm1(z);
        else mean=-b/a;
    }
    if(abs(mean)>Wide(std::numeric_limits<double>::max()))
        throw Error(ErrorKind::Arithmetic,"The analytical linear Itô mean exceeds binary64 range.");
    return mean.convert_to<double>();
}
}
