#include "penta/material_laws.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace penta::mp {
namespace {
using Id=std::size_t;
void need(bool ok,const char* reason) {
    if(!ok) throw std::invalid_argument(reason);
}

void validName(const std::string& name) {
    need(!name.empty() && name.size()<=255 && name.find_first_not_of(" \r\t\n")!=std::string::npos &&
         name.find('\0')==std::string::npos,"Invalid material property name.");
}

// Cholesky, with a relative symmetry check. Scalar laws can have either
// sign, e.g. thermal expansion. Tensor laws model positive conductivity.
void admissible(std::span<const double> row) {
    need(row.size()==1 || row.size()==4 || row.size()==9,
         "Expected a scalar or a 2 by 2 or 3 by 3 material tensor.");
    for(double x:row) need(std::isfinite(x),"Nonfinite material property.");
    if(row.size()==1) return;
    const Id n=row.size()==4?2:3;
    long double l[3][3]{};
    for(Id i=0;i<n;++i) for(Id j=0;j<=i;++j) {
        const double a=row[n*i+j],b=row[n*j+i];
        need(std::abs(a-b)<=64*std::numeric_limits<double>::epsilon()*std::max(std::abs(a),std::abs(b)),
             "The material tensor must be symmetric.");
        long double x=a;
        for(Id k=0;k<j;++k) x-=l[i][k]*l[j][k];
        if(i==j) {
            need(x>0 && std::isfinite(x),"The material tensor must be positive definite.");
            l[i][j]=std::sqrt(x);
        } else l[i][j]=x/l[j][j];
    }
}

bool sameSign(double a,double b) {return (a>0 && b>0) || (a<0 && b<0);}

double endpoint(double a,double b,double h,double k) {
    // One-sided estimate clipped to the three-times-secant monotonicity bound.
    const double x=a+(h/(h+k))*(a-b);
    if(!sameSign(x,a)) return 0;
    if(!sameSign(a,b) && std::abs(x)>3*std::abs(a)) return 3*a;
    return x;
}

// Fritsch-Butland weighted harmonic slopes, one column at a time.
std::vector<double> slopes(const MaterialLaw& p,Id width) {
    const Id n=p.temperatures.size();
    std::vector<double> out(n*width),h(n-1),d(n-1);
    for(Id i=0;i<n-1;++i) h[i]=p.temperatures[i+1]-p.temperatures[i];
    for(Id c=0;c<width;++c) {
        for(Id i=0;i<n-1;++i) {
            d[i]=(p.samples[(i+1)*width+c]-p.samples[i*width+c])/h[i];
            need(std::isfinite(d[i]),"Unrepresentable material table secant.");
        }
        out[c]=n==2?d[0]:endpoint(d[0],d[1],h[0],h[1]);
        out[(n-1)*width+c]=n==2?d[0]:endpoint(d[n-2],d[n-3],h[n-2],h[n-3]);
        for(Id i=1;i<n-1;++i) if(sameSign(d[i-1],d[i])) {
            const long double w=2.L*h[i]+h[i-1],v=h[i]+2.L*h[i-1];
            out[i*width+c]=static_cast<double>((w+v)/(w/d[i-1]+v/d[i]));
        }
    }
    for(double a:out) need(std::isfinite(a),"Material table slope overflow.");
    return out;
}
} // namespace

struct MaterialLibrary::Entry {
    MaterialLaw law;
    Id width=1;
    std::optional<Expression> expr;
    std::vector<double> tangents;
    explicit Entry(const MaterialLaw& input):law(input) {
        parseUnit(law.unit);
        need(law.interpolation=="linear" || law.interpolation=="pchip",
             "Choose linear or pchip interpolation.");
        need(law.extrapolation=="error" || law.extrapolation=="constant",
             "Choose error or constant extrapolation.");
        const bool tabulated=!law.temperatures.empty() || !law.samples.empty();
        need(int(!law.values.empty())+int(!law.formula.empty())+int(tabulated)==1,
             "Supply just one property source: values, formula or temperature table.");
        if(!tabulated) {
            need(law.interpolation=="linear" && law.extrapolation=="error" && law.temperatureUnit=="K",
                 "Temperature table options require a table.");
            if(!law.formula.empty())
                expr.emplace(law.formula,std::vector<std::string>{"x","y","z","T"});
            else {
                admissible(law.values);
                width=law.values.size();
            }
            return;
        }
        const Id n=law.temperatures.size();
        need(n>=2 && n<=100000 && law.samples.size()%n==0,
             "Supply 2 to 100000 temperatures and a complete property row for each.");
        width=law.samples.size()/n;
        const auto rows=std::span<const double>(law.samples);
        for(Id i=0;i<n;++i) {
            auto& t=law.temperatures[i];
            t=convert(t,law.temperatureUnit,"K");
            need(t>=0 && (!i || t>law.temperatures[i-1]),
                 "Use strictly increasing absolute temperatures in the table.");
            admissible(rows.subspan(i*width,width));
        }
        if(law.interpolation=="pchip") tangents=slopes(law,width);
    }

    double value(double t,const Point& x,Id c,double* derivative) const {
        if(expr) {
            std::array<double,4> in{x[0],x[1],x[2],t},g{};
            if(!derivative) return expr->evaluate(in);
            const double y=expr->evaluate(in,g,3,4);
            *derivative=g[3];
            return y;
        }
        if(derivative) *derivative=0;
        if(!law.values.empty()) return law.values[c];
        const auto& knots=law.temperatures;
        if(t<knots.front() || t>knots.back()) {
            if(law.extrapolation=="error") throw std::domain_error("Temperature outside the material table.");
            return law.samples[(t<knots.front()?0:knots.size()-1)*width+c];
        }
        const Id end=std::min<Id>(knots.size()-1,std::upper_bound(knots.begin(),knots.end(),t)-knots.begin());
        const Id start=end-1;
        const double h=knots[end]-knots[start],s=(t-knots[start])/h;
        if(tangents.empty()) {
            const double a=law.samples[start*width+c],b=law.samples[end*width+c];
            if(derivative) *derivative=(b-a)/h;
            return std::lerp(a,b,s);
        }
        // PCHIP is monotone per entry. The tensor may still lose positive
        // definiteness between knots, so check the complete interpolant.
        Tensor row{};
        for(Id j=0;j<width;++j) {
            const Id ia=start*width+j,ib=end*width+j;
            const double a=law.samples[ia],b=law.samples[ib],u=tangents[ia],v=tangents[ib];
            row[j]=a*(1-s)*(1-s)*(1+2*s)+b*s*s*(3-2*s)+h*s*(1-s)*(u*(1-s)-v*s);
            if(derivative && j==c) *derivative=6*s*(1-s)*(b-a)/h+u*(1-s)*(1-3*s)+v*s*(3*s-2);
        }
        admissible(std::span<const double>(row).first(width));
        return row[c];
    }
};

void MaterialLibrary::add(const MaterialLaw& law) {
    validName(law.name);
    need(!entries_.contains(law.name) && !mechanical_.contains(law.name),"Duplicate material property name.");
    entries_.emplace(law.name,std::make_shared<Entry>(law));
}

Id MaterialLibrary::width(const std::string& name) const {
    const auto it=entries_.find(name);
    need(it!=entries_.end(),"Unknown material property.");
    return it->second->width;
}

double MaterialLibrary::evaluate(const std::string& name,const std::string& expectedUnit,
                                 double T,Point x,double* dT,Id coordinate) const {
    need(coordinate<width(name),"Material coordinate is out of range.");
    need(std::isfinite(T) && std::isfinite(x[0]) && std::isfinite(x[1]) && std::isfinite(x[2]),
         "Nonfinite material input.");
    const auto& e=*entries_.at(name);
    double slope{};
    const double y=e.value(T,x,coordinate,dT?&slope:nullptr);
    const double result=convert(y,e.law.unit,expectedUnit);
    if(dT) *dT=convert(slope,e.law.unit,expectedUnit);
    return result;
}

void MaterialLibrary::addMechanical(const std::string& name,const MechanicalLaw& law) {
    validName(name);
    need(!entries_.contains(name) && !mechanical_.contains(name),"Duplicate material name.");
    need(law.density>0 && std::isfinite(law.density) && law.relaxationFraction>=0 &&
         law.relaxationFraction<1 && law.relaxationTime>=0 && std::isfinite(law.relaxationTime) &&
         (!law.relaxationFraction || law.relaxationTime>0),
         "Expected positive density and a valid relaxation fraction and time.");
    const auto& m=law.elastic;
    const SolidLaw solid(m,m.poisson==.5 || std::isinf(m.bulk));
    need(!law.relaxationFraction || !solid.finiteStrain(),"Stress relaxation requires small strain.");
    mechanical_.emplace(name,law);
}

const MechanicalLaw& MaterialLibrary::mechanical(const std::string& name) const {
    const auto it=mechanical_.find(name);
    need(it!=mechanical_.end(),"Unknown mechanical material.");
    return it->second;
}

void MaterialLibrary::addRegion(DynamicStudy& study,const std::string& name,
                                const std::string& selection,double freeStrain) const {
    const auto& law=mechanical(name);
    need(std::isfinite(freeStrain) && (!law.relaxationFraction || (!freeStrain && !study.solid.freeStrain)),
         "Relaxing solids require zero free strain.");
    need(!study.tension && !study.solid.mixed,"Use a displacement solid for mechanical dynamics.");
    if(!study.solid.regions.empty() || study.relaxationFraction || study.relaxationTime)
        need(study.relaxationFraction==law.relaxationFraction && study.relaxationTime==law.relaxationTime,
             "All dynamic regions must share the same relaxation parameters.");
    SolidLaw validated(law.elastic,false,study.solid.mode=="plane_stress");
    study.solid.regions.push_back({selection,law.elastic,law.density,freeStrain});
    study.relaxationFraction=law.relaxationFraction;
    study.relaxationTime=law.relaxationTime;
}
} // namespace penta::mp
