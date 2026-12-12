#include "ode/ito_refinement.hpp"

#include <boost/multiprecision/cpp_int.hpp>

namespace penta::ode::ito::refinement_detail {
namespace {
using boost::multiprecision::cpp_int;
using Rational=boost::multiprecision::cpp_rational;

Rational exactDyadic(double value) {
    if(value==0)return 0;
    int exponent=0;
    const auto fraction=std::frexp(value,&exponent);
    const auto mantissa=static_cast<std::int64_t>(std::ldexp(fraction,53));
    exponent-=53;
    if(exponent>=0)return Rational(cpp_int(mantissa)<<exponent);
    return Rational(mantissa)/(cpp_int(1)<<-exponent);
}
}

std::vector<double> stratonovichDrift(std::span<const double> drift,std::span<const double> diffusion) {
    const auto b=diffusion.size();
    if(b==1)return {drift.begin(),drift.end()};
    std::vector<Rational> exact(std::max(drift.size(),2*b-2)),noise;
    noise.reserve(b);
    for(const auto coefficient:diffusion)noise.push_back(exactDyadic(coefficient));
    for(std::size_t i=0;i<drift.size();++i)exact[i]=exactDyadic(drift[i]);
    // Each contribution uses the exact dyadic values of the original binary64 input.
    // Addition precedes rounding so opposing coefficients cancel exactly.
    for(std::size_t i=0;i<b;++i)for(std::size_t j=1;j<b;++j)
        exact[i+j-1]+=noise[i]*noise[j]*j/2;
    while(exact.size()>1&&exact.back()==0)exact.pop_back();

    std::vector<double> combined;
    combined.reserve(exact.size());
    for(const auto& coefficient:exact) {
        const auto rounded=coefficient.convert_to<double>();
        if(!std::isfinite(rounded)||(rounded==0&&coefficient!=0))
            throw Error(ErrorKind::Arithmetic,"The converted Itô drift has a coefficient beyond the binary64 range.");
        combined.push_back(rounded);
    }
    return combined;
}
} // namespace penta::ode::ito::refinement_detail
