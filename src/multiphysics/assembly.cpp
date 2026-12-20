#include "penta/assembly.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id=std::size_t;
void finite(double v) {
    if (!std::isfinite(v)) throw std::domain_error("Nonfinite constitutive value or partial derivative.");
}
}
SpatialLaw::SpatialLaw(double constant):factor_(constant) { finite(constant); }
SpatialLaw::SpatialLaw(std::string_view text,int d,const std::vector<std::string>& names,
                       const std::vector<Parameter>& params,double factor,bool gradients)
    : dimension_(d),width_(names.size()),factor_(factor),gradients_(gradients) {
    if ((d!=2 && d!=3) || width_>16 || params.size()>96)
        throw std::invalid_argument("Invalid spatial dimension or local law size.");
    finite(factor);
    std::vector<std::string> symbols{"x","y"};
    if (d==3) symbols.push_back("z");
    symbols.push_back("t");
    for (const auto& p:params) {
        const auto v=p.value*parseUnit(p.unit).scale;
        finite(v);
        constants_.push_back(v);
        symbols.push_back(p.name);
    }
    const auto first=symbols.size();
    symbols.insert(symbols.end(),names.begin(),names.end());
    // Preserve the full parameter budget for laws without spatial derivatives.
    // Keep the complete symbol table for ordinary models to diagnose collisions.
    if (gradients_ && symbols.size()+width_*d>128) {
        gradients_=false;
        for (const auto& name:names)
            for (int k=0;k<d;++k)
                if (text.find(name+"_"+"xyz"[k])!=std::string_view::npos) gradients_=true;
    }
    if (gradients_) for (const auto& name:names)
        for (int k=0;k<d;++k) symbols.push_back(name+"_"+"xyz"[k]);
    expression_.emplace(text,symbols);
    for (Id i=0;i<width_;++i) {
        bool active=expression_->uses(first+i);
        if (gradients_) for (int k=0;k<d;++k)
            active|=expression_->uses(first+width_+i*d+k);
        if (active) dependencies_.push_back(i);
    }
}

double SpatialLaw::evaluate(const Point& p,double t,std::span<const Sample> state,std::span<Sample> jac) const {
    if (!jac.empty() && jac.size()!=state.size()) throw std::invalid_argument("Spatial derivative width mismatch.");
    std::fill(jac.begin(),jac.end(),Sample{});
    if (!expression_) return factor_;
    if (state.size()!=width_) throw std::invalid_argument("Spatial law input count mismatch.");
    std::array<double,128> values{},partials{};
    const int d=dimension_;
    std::copy_n(p.begin(),d,values.begin());
    values[d]=t;
    std::copy(constants_.begin(),constants_.end(),values.begin()+d+1);
    const Id first=d+1+constants_.size();
    const Id end=first+width_*(gradients_?d+1:1);
    for (Id i=0;i<width_;++i) {
        values[first+i]=state[i].value;
        if (gradients_) std::copy_n(state[i].gradient.begin(),d,values.begin()+first+width_+i*d);
    }
    const auto result=factor_*expression_->evaluate({values.data(),end},
        {partials.data(),jac.empty()?0:end},first,end);
    finite(result);
    if (!jac.empty()) for (auto j:dependencies_) {
        jac[j].value=factor_*partials[first+j];
        finite(jac[j].value);
        if (gradients_) for (int k=0;k<d;++k) {
            jac[j].gradient[k]=factor_*partials[first+width_+j*d+k];
            finite(jac[j].gradient[k]);
        }
    }
    return result;
}

void evaluateLaw(const ConstitutiveLaw& law,int d,Id u,const Point& p,double t,
                 std::span<const Sample> state,bool derivatives,bool heating,ElementResponse& r) {
    if ((d!=2 && d!=3) || u>=state.size() || state.size()>16)
        throw std::invalid_argument("Invalid assembly width, coordinate or dimension.");
    r={};
    const Id n=derivatives?state.size():0;
    std::array<Sample,16> dk{},dq{};
    const double D=law.diffusion.evaluate(p,t,state,{dk.data(),n});
    if (D<0 || (law.positiveDiffusion && D==0))
        throw std::domain_error("Invalid diffusivity or conductivity.");
    r.source=law.source.evaluate(p,t,state,{dq.data(),n});
    for (Id j=0;j<n;++j) {
        r.jac[j].sourceValue=dq[j].value;
        r.jac[j].sourceGradient=dq[j].gradient;
    }
    for (int a=0;a<d;++a) {
        const double g=state[u].gradient[a];
        r.flux[a]=law.flux[a].evaluate(p,t,state,{dq.data(),n})-D*g;
        finite(r.flux[a]);
        if (heating) r.power-=r.flux[a]*g;
        for (Id j=0;j<n;++j) {
            auto& J=r.jac[j];
            J.fluxValue[a]=dq[j].value-dk[j].value*g;
            finite(J.fluxValue[a]);
            if (heating) {
                r.powerJac[j].value-=J.fluxValue[a]*g;
                finite(r.powerJac[j].value);
            }
            for (int b=0;b<d;++b) {
                const bool own=(u==j && a==b);
                auto& df=J.fluxGradient[3*a+b];
                df=dq[j].gradient[b]-dk[j].gradient[b]*g-(own?D:0);
                finite(df);
                if (heating) {
                    r.powerJac[j].gradient[b]-=df*g+(own?r.flux[a]:0);
                    finite(r.powerJac[j].gradient[b]);
                }
            }
        }
    }
    finite(r.power);
}
} // namespace penta::mp
