#include "penta/evolution.hpp"
#include "penta/expression.hpp"
#include "timed_volume.hpp"
#include "trace_system.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id=std::size_t;

void require(bool ok,const std::string& why) {
    if (!ok) throw std::invalid_argument(why);
}
template<class T> const T& named(const std::vector<T>& list,const std::string& name) {
    for (const auto& item:list) if (item.name==name) return item;
    throw std::invalid_argument("Unknown transient model item '"+name+"'.");
}
std::vector<std::string> positions(int d) {
    return d==2 ? std::vector<std::string>{"x","y","t"} : std::vector<std::string>{"x","y","z","t"};
}

std::vector<double> initialValues(const Field& field,const std::vector<Point>& points,
                                  int d,double t,const Check& check) {
    require(field.initial.empty(),"Use one initial expression or numeric data for '"+field.name+"'.");
    Expression law(field.initialExpression,positions(d));
    std::vector<double> values;
    values.reserve(points.size());
    for (Id i=0;i<points.size();++i) {
        if (check && i%512==0) check();
        std::array<double,4> p{};
        std::copy_n(points[i].begin(),d,p.begin());
        p[d]=t;
        values.push_back(law.evaluate({p.data(),Id(d+1)}));
    }
    return values;
}

// A capacity multiplies du/dt. Thus its unit is (source unit)*s/(field unit),
// independent of whether the integration measure is volume or surface area.
double capacity(const Quantity& q,const Field& f,Id coordinate) {
    if (q.values.empty() && q.unit.empty() && f.physics=="electric") return 0;
    require(q.values.size()==1 || q.values.size()==f.width,
            "Supply capacity and capacity_unit for field '"+f.name+"'.");
    const auto unit="("+sourceUnit(f)+")*s/("+f.unit+")";
    const double value=q.values[q.values.size()==1?0:coordinate]*scaleToSI(q.unit,unit);
    require(std::isfinite(value) && value>=0,"Expected finite nonnegative capacity for '"+f.name+"'.");
    return value;
}

const Quantity& capacityProperty(const Material& m,const Field& f) {
    const auto key=f.name+"_capacity";
    for (const auto& prop:m.properties) if (prop.name==key) {
        require(prop.expression.empty(),"Capacity '"+key+"' must be constant in a material.");
        return prop.data;
    }
    return f.capacity;
}

struct SurfaceProgram {
    Id d=0;
    std::optional<Expression> source,rate;
    double rateScale=1;
    void operator()(double time,const Point& point,double s,std::span<const double> volume,
                    SurfaceResponse& r) const {
        // [x,y,(z),t,trace_1,...,trace_n,s]. Differentiate only state entries.
        std::array<double,21> x{},dx{};
        const Id first=d+1, last=first+volume.size();
        if (last>=x.size()) throw std::invalid_argument("Too many trace fields.");
        std::copy_n(point.begin(),d,x.begin());
        x[d]=time;
        std::copy(volume.begin(),volume.end(),x.begin()+first);
        x[last]=s;
        auto eval=[&](const std::optional<Expression>& expr,double scale,double& value,
                      double& slope,std::vector<double>& trace) {
            trace.resize(volume.size());
            if (!expr) {
                value=slope=0;
                std::fill(trace.begin(),trace.end(),0.);
                return;
            }
            value=scale*expr->evaluate({x.data(),last+1},{dx.data(),last+1},first,last+1);
            slope=scale*dx[last];
            for (Id i=0;i<volume.size();++i) trace[i]=scale*dx[first+i];
        };
        eval(source,1,r.source,r.sourceSurface,r.sourceVolume);
        eval(rate,rateScale,r.exchange,r.exchangeSurface,r.exchangeVolume);
    }
};

SurfaceProblem boundaryField(const Component& c,const Field& field,const std::vector<std::string>& names,
                             const Problem& base,const TimeOptions& time,const Check& check) {
    require(field.type==FieldType::Real && field.width==1 && field.physics=="equation",
            "Surface fields require a scalar equation with an areal source_unit.");
    require(!field.selection.empty(),"Choose a named exterior boundary selection for '"+field.name+"'.");
    const auto& selection=named(c.selections,field.selection);
    require(selection.entity==Entity::Boundary,"A surface field needs exterior facets.");
    SurfaceProblem p;
    p.facets=select(c.mesh,selection,check);
    p.capacity=capacity(field.capacity,field,0);
    require(p.capacity>0,"Surface capacity must be positive.");
    if (!field.initialExpression.empty()) {
        const auto surface=buildSurface(base.mesh,p.facets,base.thickness,check);
        p.initial=initialValues(field,surface.points,c.mesh.dimension,time.start,check);
    } else if (!field.initial.empty()) p.initial=field.initial;
    for (const auto& bc:c.conditions)
        require(bc.field!=field.name,"Surface fields have natural no-flux rims. Apply volume conditions to volume fields.");
    auto symbols=positions(c.mesh.dimension);
    symbols.insert(symbols.end(),names.begin(),names.end());
    symbols.push_back(field.name);
    Expression("0",symbols); // detect duplicate and reserved names
    SurfaceProgram law;
    law.d=c.mesh.dimension;
    bool hasDiffusion=false;
    for (const auto& e:c.equations) if (e.field==field.name) {
        require(e.material.empty() && e.coordinate<=1 && e.flux==std::array<std::string,3>{},
                "A surface equation accepts uniform diffusion and a local source.");
        if (!e.diffusion.empty()) {
            require(!hasDiffusion,"Repeated surface diffusion term.");
            p.diffusion=Expression(e.diffusion,{}).evaluate({});
            require(p.diffusion>=0,"Surface diffusion cannot be negative.");
            hasDiffusion=true;
        }
        if (!e.source.empty()) {
            require(!law.source,"Repeated surface source term.");
            law.source.emplace(e.source,symbols);
        }
    }
    for (const auto& link:c.exchanges) if (link.surface==field.name) {
        require(!law.rate,"Use one exchange law per surface field.");
        const auto& donor=named(c.fields,link.volume);
        auto it=std::find(names.begin(),names.end(),link.volume);
        require(it!=names.end() && donor.type==FieldType::Real && donor.location==Entity::Region,
                "Select a scalar volume field for surface exchange.");
        p.volumeField=static_cast<Id>(it-names.begin());
        law.rateScale=scaleToSI(link.unit,fluxUnit(donor));
        scaleToSI(link.unit,sourceUnit(field));
        law.rate.emplace(link.rate,symbols);
    }
    p.law=std::move(law);
    return p;
}
} // namespace

TransientProblem compileTransient(const Model& model,const SystemStudy& study,
                                  const TimeOptions& time,const Check& check) {
    if (check) check();
    require(study.options.coupling==Coupling::FullyCoupled,
            "Transient integration requires fully coupled Newton updates.");
    require(std::isfinite(time.end-time.start) && time.end>time.start &&
            std::isfinite(time.step) && time.step>0,"Invalid transient time range or step.");
    const auto& c=named(model.components,study.component);
    SystemStudy bulk=study;
    bulk.fields.clear();
    std::vector<const Field*> surface;
    std::vector<std::string> names;
    std::set<std::string> selected;
    for (const auto& name:study.fields) {
        const auto& field=named(c.fields,name);
        require(selected.insert(name).second,"Repeated transient study field '"+name+"'.");
        require(field.width>0 && field.width<=16-names.size()-surface.size(),
                "Use up to 16 transient coordinates including surfaces.");
        if (field.location==Entity::Boundary) {
            require(field.width==1,"Surface fields are scalar.");
            surface.push_back(&field);
        } else {
            require(field.location==Entity::Region && surface.empty(),
                    "List region fields first, followed by exterior boundary fields.");
            bulk.fields.push_back(name);
            for (Id i=0;i<field.width;++i)
                names.push_back(field.width==1 ? name : name+"_"+std::to_string(i+1));
        }
    }
    require(!bulk.fields.empty(),"A transient study needs at least one region field.");
    for (const auto& x:c.exchanges) {
        require(named(c.fields,x.volume).location==Entity::Region &&
                named(c.fields,x.surface).location==Entity::Boundary,"Exchange must run from volume to surface.");
        require(selected.count(x.volume)==selected.count(x.surface),
                "Include both fields of each active exchange in the same study.");
    }
    TransientProblem result;
    result.time=time;
    std::vector<Id> materials;
    result.volume=detail::compileVolume(model,bulk,check,&result.law,&materials);
    result.volume.initial.resize(names.size());
    for (const auto& name:bulk.fields) {
        const auto& f=named(c.fields,name);
        if (!f.capacity.values.empty() || !f.capacity.unit.empty()) capacity(f.capacity,f,0);
        for (Id a=0;a<f.width;++a) {
            if (check) check();
            const Id coordinate=result.capacity.size();
            std::vector<double> values;
            for (const auto& m:c.materials)
                values.push_back(capacity(capacityProperty(m,f),f,a));
            auto& cells=result.capacity.emplace_back();
            cells.reserve(materials.size());
            for (const auto id:materials) cells.push_back(values.at(id));
            if (!f.initialExpression.empty()) {
                const auto traces=detail::prepareTraces(result.volume.equations[coordinate],nullptr,check);
                result.volume.initial[coordinate]=initialValues(f,traces.mesh.points,c.mesh.dimension,time.start,check);
            }
        }
    }
    for (const auto* s:surface) {
        if (check) check();
        result.surfaces.push_back(boundaryField(c,*s,names,result.volume.equations.front(),time,check));
    }
    return result;
}
} // namespace penta::mp
