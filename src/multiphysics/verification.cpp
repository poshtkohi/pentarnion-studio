#include "penta/verification.hpp"
#include <cmath>
#include <numeric>
#include <stdexcept>
#include <sstream>
#include <iomanip>
#include <locale>
#include <algorithm>

namespace penta::mp {
namespace {
void ensure(bool ok,const char* why) {if(!ok) throw std::invalid_argument(why);}
double checked(double x) {
    if(!std::isfinite(x)) throw std::domain_error("Nonfinite verification data.");
    return x;
}
}
ErrorReport verifyField(const Domain& d,std::span<const double> values,const ExactField& exact,
                        double time,const Check& check) {
    ensure(values.size()==d.points.size() && !values.empty() && exact && !d.elements.empty()
           && d.corners>=2 && d.corners<=4,"Expected a scalar P1 field and a reference.");
    checked(time);
    ErrorReport result;
    result.nodalError.resize(values.size());
    for(std::size_t i=0;i<values.size();++i) {
        if(check && !(i%1024)) check();
        const double e=checked(values[i]-exact(d.points[i],time));
        result.nodalError[i]=e;
        result.maximum=std::max(result.maximum,std::abs(e));
    }
    const auto& rule=quadrature(d.corners-1,6);
    std::size_t index=0;
    for(const auto& el:d.elements) {
        if(check && !(index++%32)) check();
        ensure(checked(el.measure)>0,"Invalid element measure.");
        result.measure+=el.measure;
        for(const auto& q:rule) {
            Point x{};
            double value=0;
            for(int i=0;i<d.corners;++i) {
                const auto j=el.cell.nodes[i];
                const auto& p=d.points.at(j);
                value+=q.bary[i]*values[j];
                for(int k=0;k<3;++k) x[k]+=q.bary[i]*p[k];
            }
            const double target=checked(exact(x,time)),factor=q.weight*el.measure;
            result.l2+=factor*(value-target)*(value-target);
            result.referenceNorm+=factor*target*target;
        }
    }
    result.l2=checked(std::sqrt(result.l2));
    result.referenceNorm=checked(std::sqrt(result.referenceNorm));
    std::ostringstream json;
    json.imbue(std::locale::classic());
    json<<std::setprecision(17)<<R"({"schema":"PentaFieldError/1","time":)"<<time
        <<R"(,"nodes":)"<<values.size()<<R"(,"elements":)"<<d.elements.size()
        <<R"(,"quadrature":6,"measure":)"<<checked(result.measure)
        <<R"(,"l2_error":)"<<result.l2<<R"(,"max_error":)"<<result.maximum
        <<R"(,"reference_norm":)"<<result.referenceNorm<<"}";
    result.json=json.str();
    return result;
}

double convergenceOrder(std::span<const double> h,std::span<const double> e) {
    ensure(h.size()==e.size() && h.size()>=2,"Supply matching positive mesh sizes and errors.");
    double x=0,y=0,xx=0,xy=0;
    for(std::size_t i=0;i<h.size();++i) {
        ensure(checked(h[i])>0 && checked(e[i])>0,"Sizes and errors must be positive.");
        const auto dx=std::log(h[i])-x,dy=std::log(e[i])-y;
        x+=dx/double(i+1); y+=dy/double(i+1);
        xx+=dx*(std::log(h[i])-x); xy+=dx*(std::log(e[i])-y);
    }
    ensure(xx>1.e-24,"At least two distinct mesh sizes are required.");
    return checked(xy/xx);
}

double checkTangent(const ResidualFunction& evaluate,const LinearAction& product,std::span<const double> x,
                    const Check& check) {
    ensure(!x.empty() && evaluate && product,"Missing tangent or state.");
    const auto n=x.size();
    std::vector<double> d(n),v(n),a(n),b(n),state(n),assembled(n);
    std::vector<JacobianEntry> entries;
    evaluate(x,a,&entries);
    double error=0,norm=0;
    for(int trial=1;trial<=2;++trial) {
        if(check) check();
        for(std::size_t i=0;i<n;++i) d[i]=std::sin(double(trial)*(i+1))*std::max(1.,std::abs(x[i]));
        constexpr double h=4.e-6;
        for(std::size_t i=0;i<n;++i) state[i]=x[i]+h*d[i];
        evaluate(state,a,nullptr);
        for(std::size_t i=0;i<n;++i) state[i]=x[i]-h*d[i];
        evaluate(state,b,nullptr);
        product(d,v);
        std::fill(assembled.begin(),assembled.end(),0.);
        for(const auto& [i,j,val]:entries) assembled.at(i)+=val*d.at(j);
        for(std::size_t i=0;i<n;++i) {
            error=std::max({error,checked(std::abs(v[i]-(a[i]-b[i])/(2*h))),
                            checked(std::abs(v[i]-assembled[i]))});
            norm=std::max(norm,std::abs(v[i]));
        }
    }
    return error/std::max(1.,norm);
}
} // namespace penta::mp
