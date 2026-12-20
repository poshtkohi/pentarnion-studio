#include "penta/mp.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

namespace penta::mp {
namespace {
using Symbol = std::pair<std::string_view,Unit>;
// Dimensions in order m, kg, s, A, K, mol, cd. No affine temperature scales.
constexpr Symbol symbols[]{
    {"1",{}}, {"m",{{1}}}, {"kg",{{0,1}}}, {"g",{{0,1},1e-3}},
    {"s",{{0,0,1}}}, {"A",{{0,0,0,1}}}, {"K",{{0,0,0,0,1}}},
    {"mol",{{0,0,0,0,0,1}}}, {"cd",{{0,0,0,0,0,0,1}}},
    {"Hz",{{0,0,-1}}}, {"N",{{1,1,-2}}}, {"Pa",{{-1,1,-2}}},
    {"J",{{2,1,-2}}}, {"W",{{2,1,-3}}}, {"C",{{0,0,1,1}}},
    {"V",{{2,1,-3,-1}}}, {"S",{{-2,-1,3,2}}}, {"Ohm",{{2,1,-3,-2}}},
    {"F",{{-2,-1,4,2}}}, {"T",{{0,1,-2,-1}}}, {"H",{{2,1,-2,-2}}},
    {"Wb",{{2,1,-2,-1}}}, {"L",{{3},1e-3}}
};
constexpr std::pair<std::string_view,double> prefixes[]{
    {"da",1e1}, {"T",1e12}, {"G",1e9}, {"M",1e6}, {"k",1e3}, {"h",1e2},
    {"d",1e-1}, {"c",1e-2}, {"m",1e-3}, {"u",1e-6}, {"µ",1e-6}, {"μ",1e-6},
    {"n",1e-9}, {"p",1e-12}, {"f",1e-15}
};
Unit symbol(std::string_view name) {
    for (const auto& [key,value] : symbols) if (name==key) return value;
    for (const auto& [p,factor] : prefixes) {
        if (!name.starts_with(p)) continue;
        for (const auto& [key,value] : symbols)
            if (key!="1" && key!="kg" && name.substr(p.size())==key)
                return {value.dimensions,value.scale*factor};
    }
    throw std::invalid_argument("Unknown SI unit '"+std::string(name)+"'. Use K for absolute temperature.");
}
class Parser {
    std::string_view text;
    void skip() { while (!text.empty() && (text[0]==' ' || text[0]=='\t')) text.remove_prefix(1); }
    bool take(char c) {
        skip();
        if (!text.starts_with(c)) return false;
        text.remove_prefix(1);
        return true;
    }
    int power() {
        if (!take('^')) return 1;
        int sign=take('-')?-1:1;
        if (sign==1) take('+');
        skip();
        int n=0;
        if (text.empty() || text[0]<'0' || text[0]>'9') throw std::invalid_argument("Expected integer unit power.");
        while (!text.empty() && text[0]>='0' && text[0]<='9') {
            n=10*n+(text[0]-'0');
            if (n>16) throw std::invalid_argument("Unit exponent exceeds 16.");
            text.remove_prefix(1);
        }
        return sign*n;
    }
    Unit product(unsigned depth) {
        if (depth>12) throw std::invalid_argument("Too many nested units.");
        Unit result;
        int sign=1;
        for (;;) {
            Unit factor;
            if (take('(')) {
                factor=product(depth+1);
                if (!take(')')) throw std::invalid_argument("Missing ')' in unit.");
            } else {
                const auto part=text.substr(0,text.find_first_of(" \t*/^()"));
                if (part.empty()) throw std::invalid_argument("Expected a unit symbol.");
                factor=symbol(part);
                text.remove_prefix(part.size());
            }
            const int exponent=sign*power();
            for (std::size_t i=0;i<7;++i) {
                result.dimensions[i]+=factor.dimensions[i]*exponent;
                if (std::abs(result.dimensions[i])>128) throw std::invalid_argument("Unit dimension overflow.");
            }
            result.scale*=std::pow(factor.scale,exponent);
            if (!std::isnormal(result.scale)) throw std::invalid_argument("Unit scale is out of range.");
            if (take('*')) sign=1;
            else if (take('/')) sign=-1;
            else return result;
        }
    }
public:
    explicit Parser(std::string_view s):text(s) {}
    Unit read() {
        if (text.size()>128) throw std::invalid_argument("Unit expression exceeds 128 bytes.");
        auto u=product(0);
        if (!text.empty()) throw std::invalid_argument("Use explicit * and / in unit expressions.");
        return u;
    }
};
} // namespace

Unit parseUnit(std::string_view text) { return Parser(text).read(); }
double scaleToSI(std::string_view actual,std::string_view expected) {
    auto from=parseUnit(actual);
    if (from.dimensions!=parseUnit(expected).dimensions)
        throw std::invalid_argument("Incompatible units '"+std::string(actual)+"' and '"+std::string(expected)+"'.");
    return from.scale;
}
double convert(double value,std::string_view from,std::string_view to) {
    if (!std::isfinite(value)) throw std::invalid_argument("Nonfinite quantity.");
    const auto source=parseUnit(from),target=parseUnit(to);
    if (source.dimensions!=target.dimensions)
        throw std::invalid_argument("Incompatible units '"+std::string(from)+"' and '"+std::string(to)+"'.");
    // Combine binary exponents at the end so an intermediate ratio cannot
    // overflow when the requested quantity itself is representable.
    int a=0,b=0,c=0;
    const double u=std::frexp(value,&a)*std::frexp(source.scale,&b)/std::frexp(target.scale,&c);
    const double result=std::scalbn(u,a+b-c);
    if (!std::isfinite(result) || (value!=0 && result==0))
        throw std::invalid_argument("Converted quantity is out of range.");
    return result;
}
} // namespace penta::mp
