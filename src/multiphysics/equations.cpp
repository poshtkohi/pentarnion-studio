#include "penta/equations.hpp"
#include "penta/expression.hpp"
#include "model_detail.hpp"
#include "timed_volume.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <set>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id=std::size_t;
using Formula=std::optional<Expression>;
constexpr Id maxSymbols=128;

void require(bool ok,const std::string& why) {
    if (!ok) throw std::invalid_argument(why);
}

template<class T>
const T& named(const std::vector<T>& items,const std::string& name,const char* kind) {
    auto it=std::find_if(items.begin(),items.end(),[&](const auto& v){return v.name==name;});
    if (it==items.end()) throw std::invalid_argument("Unknown "+std::string(kind)+" '"+name+"'.");
    return *it;
}

struct Coordinate {
    const Field* field;
    Id index;
};

struct Law {
    Tensor conductivity{};
    double source=0;
    Formula diffusion, generation;
    double kScale=1, sScale=1;
    std::array<Formula,3> extra;
};
struct Region {
    std::vector<Law> laws;
    std::vector<double> constants;
};

// Symbol order is [x,y,(z), u,u_x,u_y,(u_z), v,..., (t), material constants].
// Only the values and gradients participate in the Newton matrix.
struct Program {
    Id d=0;
    bool timed=false;
    std::vector<Region> regions;
    std::vector<Id> material;
    std::vector<std::pair<Id,Id>> joule;
    Id offset(Id i) const { return d+i*(d+1); }

    void operator()(Id cell,const Point& position,std::span<const Sample> state,
                    std::span<Response> out,double time=0) const {
        const auto& region=regions.at(material.at(cell));
        const Id n=region.laws.size();
        if (state.size()!=n || out.size()!=n) throw std::invalid_argument("Invalid number of samples or responses.");
        std::array<double,maxSymbols> symbols{},partial{};
        std::copy_n(position.begin(),d,symbols.begin());
        for (Id j=0;j<n;++j) {
            symbols[offset(j)]=state[j].value;
            std::copy_n(state[j].gradient.begin(),d,symbols.begin()+offset(j)+1);
        }
        Id firstConstant=offset(n);
        if (timed) symbols[firstConstant++]=time;
        std::copy(region.constants.begin(),region.constants.end(),symbols.begin()+firstConstant);
        const Id count=firstConstant+region.constants.size();
        auto eval=[&](const Expression& law) {
            return law.evaluate({symbols.data(),count},{partial.data(),count},d,offset(n));
        };
        for (Id i=0;i<n;++i) {
            const auto& law=region.laws[i];
            const auto& g=state[i].gradient;
            auto& r=out[i];
            r.source=law.source;
            r.jouleDensity=0;
            r.flux={};
            r.jac.assign(n,{});
            if (law.generation) {
                r.source=law.sScale*eval(*law.generation);
                for (Id j=0;j<n;++j) {
                    r.jac[j].sourceValue=law.sScale*partial[offset(j)];
                    for (Id b=0;b<d;++b)
                        r.jac[j].sourceGradient[b]=law.sScale*partial[offset(j)+1+b];
                }
            }
            if (law.diffusion) {
                const double k=law.kScale*eval(*law.diffusion);
                if (timed && (!(k>=0) || !std::isfinite(k)))
                    throw std::domain_error("Transient diffusion must be finite and nonnegative.");
                if (!timed && !(k>0 && std::isfinite(k)))
                    throw std::domain_error("Diffusion must stay positive and finite. Check the law and initial field.");
                for (Id a=0;a<d;++a) {
                    r.flux[a]=-k*g[a];
                    r.jac[i].fluxGradient[3*a+a]=-k;
                    for (Id j=0;j<n;++j) {
                        auto& p=r.jac[j];
                        p.fluxValue[a]=-g[a]*law.kScale*partial[offset(j)];
                        for (Id b=0;b<d;++b)
                            p.fluxGradient[3*a+b]-=g[a]*law.kScale*partial[offset(j)+1+b];
                    }
                }
            } else {
                for (Id a=0;a<d;++a) for (Id b=0;b<d;++b) {
                    r.flux[a]-=law.conductivity[3*a+b]*g[b];
                    r.jac[i].fluxGradient[3*a+b]=-law.conductivity[3*a+b];
                }
            }
            for (Id a=0;a<d;++a) if (law.extra[a]) {
                r.flux[a]+=eval(*law.extra[a]);
                for (Id j=0;j<n;++j) {
                    r.jac[j].fluxValue[a]+=partial[offset(j)];
                    for (Id b=0;b<d;++b)
                        r.jac[j].fluxGradient[3*a+b]+=partial[offset(j)+1+b];
                }
            }
        }
        // Q = J dot E, E = -grad V. Include both factors in the chain rule,
        // including derivatives of J through all other fields.
        for (const auto& [v,t]:joule) {
            const auto& current=out[v];
            auto& heat=out[t];
            for (Id a=0;a<d;++a) {
                const double e=-state[v].gradient[a];
                heat.source+=current.flux[a]*e;
                heat.jouleDensity+=current.flux[a]*e;
                heat.jac[v].sourceGradient[a]-=current.flux[a];
                for (Id j=0;j<n;++j) {
                    heat.jac[j].sourceValue+=current.jac[j].fluxValue[a]*e;
                    for (Id b=0;b<d;++b)
                        heat.jac[j].sourceGradient[b]+=current.jac[j].fluxGradient[3*a+b]*e;
                }
            }
        }
    }
};

const Property* property(const Material& m,const Field& f,bool diffusion) {
    const auto key=f.physics=="heat" ? (diffusion?"thermal_conductivity":"heat_source") :
                   f.physics=="electric" ? (diffusion?"electrical_conductivity":"current_source") :
                   f.name+(diffusion?"_diffusion":"_source");
    for (const auto& p:m.properties) if (p.name==key) return &p;
    for (const auto& p:m.properties) if (p.name==(diffusion?"conductivity":"source")) return &p;
    return nullptr;
}

Equation terms(const Component& c,const Coordinate& coord,const Material& m) {
    Equation result;
    auto add=[&](std::string& target,const std::string& text) {
        if (text.empty()) return;
        require(target.empty(),"Overlapping equation terms for field '"+coord.field->name+"' in '"+m.name+"'.");
        target=text;
    };
    for (const auto& eq:c.equations) {
        if (eq.field!=coord.field->name || (!eq.material.empty() && eq.material!=m.name) ||
            (eq.coordinate && eq.coordinate!=coord.index+1)) continue;
        add(result.diffusion,eq.diffusion);
        add(result.source,eq.source);
        for (Id a=0;a<3;++a) add(result.flux[a],eq.flux[a]);
    }
    return result;
}

Law compileLaw(const Component& c,const Material& material,const Coordinate& coord,
               const std::vector<std::string>& symbols,Id allowed,Id end) {
    const auto& f=*coord.field;
    const auto eq=terms(c,coord,material);
    auto expression=[&](const std::string& text) {
        Expression e(text,symbols);
        for (Id j=allowed;j<end;++j)
            if (e.uses(j)) throw std::invalid_argument("one_way cannot use later field symbol '"+symbols[j]+
                "' in '"+f.name+"'. Reorder fields or use fully_coupled or segregated.");
        return e;
    };
    const auto units=detail::units(f);
    Law law;
    if (!eq.diffusion.empty()) law.diffusion=expression(eq.diffusion);
    else {
        const auto* k=property(material,f,true);
        require(k,"Missing diffusion or conductivity for '"+f.name+"' in '"+material.name+"'.");
        if (!k->expression.empty()) {
            law.kScale=scaleToSI(k->data.unit,units.conductivity);
            law.diffusion=expression(k->expression);
        } else law.conductivity=detail::readTensor(k->data,units.conductivity,c.mesh.dimension);
    }
    if (!eq.source.empty()) law.generation=expression(eq.source);
    else if (const auto* q=property(material,f,false)) {
        law.sScale=scaleToSI(q->data.unit,units.source);
        if (!q->expression.empty()) law.generation=expression(q->expression);
        else {
            const auto& values=q->data.values;
            require(values.size()==1 || values.size()==f.width,"Invalid source width for '"+f.name+"'.");
            law.source=law.sScale*values[values.size()==1?0:coord.index];
        }
    }
    for (Id a=0;a<3;++a) if (!eq.flux[a].empty()) law.extra[a]=expression(eq.flux[a]);
    return law;
}

void connect(Program& prog,const Component& c,const std::vector<Coordinate>& coords,bool ordered) {
    std::set<std::pair<Id,Id>> seen;
    auto index=[&](const std::string& name) {
        for (Id i=0;i<coords.size();++i) if (coords[i].field->name==name) return i;
        throw std::invalid_argument("Coupled field '"+name+"' must be included in the study.");
    };
    for (const auto& rule:c.couplings) {
        const bool heating=rule.kind=="joule_heating";
        require(heating || rule.kind=="temperature_feedback","Unknown coupling '"+rule.kind+"'.");
        // A study of an independent donor can omit its downstream field.
        // A selected receiver always needs its incoming field in this solve.
        const auto& donor=named(c.fields,rule.from,"field");
        const auto& receiver=named(c.fields,rule.to,"field");
        require((heating?donor:receiver).physics=="electric" && (heating?receiver:donor).physics=="heat" &&
                donor.type==FieldType::Real && receiver.type==FieldType::Real,
                "Joule heating requires scalar electric to heat fields. Feedback uses heat to electric.");
        if (std::none_of(coords.begin(),coords.end(),[&](const auto& x){return x.field==&receiver;})) continue;
        const Id from=index(rule.from),to=index(rule.to);
        require(seen.emplace(from,to).second,"Repeated field coupling.");
        require(!ordered || from<to,"one_way requires each donor before its receiver. Use fully_coupled for feedback.");
        if (heating) prog.joule.emplace_back(from,to);
        else {
            const bool linked=std::any_of(prog.regions.begin(),prog.regions.end(),[&](const Region& r) {
                const auto& k=r.laws[to].diffusion;
                return k && k->uses(prog.offset(from));
            });
            require(linked,"temperature_feedback requires electrical conductivity to depend on temperature.");
        }
    }
}
} // namespace

bool needsSystem(const Component& c,const Field& f) {
    if (f.physics=="equation" || !c.equations.empty() || !c.couplings.empty() ||
        !f.initialExpression.empty() || !c.exchanges.empty()) return true;
    for (const auto& m:c.materials) for (const auto& p:m.properties)
        if (!p.expression.empty()) return true;
    return false;
}
std::string sourceUnit(const Field& f) {return detail::units(f).source;}
std::string fluxUnit(const Field& f) {return detail::units(f).flux;}

SystemProblem compileSystem(const Model& model,const SystemStudy& study,const Check& check) {
    return detail::compileVolume(model,study,check,nullptr,nullptr);
}
SystemProblem detail::compileVolume(const Model& model,const SystemStudy& study,const Check& check,
                                    TimedPointLaw* law,std::vector<Id>* materials) {
    if (check) check();
    const auto& c=named(model.components,study.component,"component");
    require(!study.fields.empty(),"Select at least one study field.");
    require(c.mesh.dimension==2 || c.mesh.dimension==3,"Use a 2D or 3D mesh.");
    std::vector<Coordinate> coords;
    std::set<std::string> selected;
    const Id d=c.mesh.dimension;
    const std::array<std::string,3> axes={"x","y","z"};
    std::vector<std::string> names(axes.begin(),axes.begin()+d);
    for (const auto& name:study.fields) {
        const auto& f=named(c.fields,name,"field");
        require(law || f.initialExpression.empty(),"Spatial initial conditions require a transient study.");
        require(selected.insert(name).second,"Repeated study field '"+name+"'.");
        require(f.width>0 && f.width<=16-coords.size(),"Coupled studies support 1 to 16 real coordinates.");
        for (Id j=0;j<f.width;++j) {
            coords.push_back({&f,j});
            auto symbol=f.width==1 ? name : name+"_"+std::to_string(j+1);
            names.push_back(symbol);
            for (Id a=0;a<d;++a) names.push_back(symbol+"_"+axes[a]);
        }
    }
    if (!law) for (const auto& link:c.exchanges)
        require(!selected.count(link.volume) && !selected.count(link.surface),
                "Surface exchange requires a transient study.");
    for (const auto& e:c.equations) {
        const auto& f=named(c.fields,e.field,"field");
        require(e.coordinate<=f.width,"Equation coordinate exceeds field width.");
        if (!e.material.empty()) named(c.materials,e.material,"material");
        require(d==3 || e.flux[2].empty(),"flux_z requires a 3D mesh.");
        require(!e.diffusion.empty() || !e.source.empty() || e.flux!=std::array<std::string,3>{},
                "An equation needs a diffusion, source or flux term.");
    }
    const Id width=coords.size();
    require(c.mesh.vertices.size()<=study.limits.maxDofs/width,"Combined coupled DOF limit exceeded.");
    require(c.mesh.cells.size()<=study.limits.maxCells,"Coupled cell limit exceeded.");
    // Bound the persistent per-coordinate mesh copies before constructing any.
    Id remaining=study.limits.maxBytes;
    auto reserve=[&](Id count,Id size) {
        require(count<=remaining/size,"Coupled model compilation exceeds the memory limit.");
        remaining-=count*size;
    };
    reserve(c.mesh.vertices.size(),width*sizeof(Point));
    reserve(c.mesh.cells.size(),width*sizeof(Cell)+sizeof(Id));
    reserve(c.mesh.boundary.size(),width*sizeof(Facet));
    reserve(c.mesh.interfaces.size(),width*sizeof(Facet));
    reserve(c.materials.size(),width*sizeof(Law)+sizeof(Region));
    auto program=std::make_shared<Program>();
    program->d=d;
    program->timed=law!=nullptr;
    program->material.resize(c.mesh.cells.size());
    SystemProblem problem;
    problem.options=study.options;
    for (const auto& coord:coords) {
        auto p=detail::compileBase(model,{study.component,coord.field->name,study.limits},
                                   coord.index,check,&program->material);
        problem.equations.push_back(std::move(p));
    }
    const bool ordered=study.options.coupling==Coupling::OneWay;
    for (const auto& m:c.materials) {
        if (check) check();
        Region region;
        auto symbols=names;
        if (law) symbols.push_back("t");
        for (const auto& prop:m.properties) if (prop.data.values.size()==1) {
            symbols.push_back(prop.name);
            region.constants.push_back(parseUnit(prop.data.unit).scale*prop.data.values.front());
        }
        require(symbols.size()<=maxSymbols,"More than 128 field, gradient, position and material symbols.");
        Expression("0",symbols); // validate reserved names even with constant coefficients
        for (Id i=0;i<width;++i) {
            if (check) check();
            try {
                region.laws.push_back(compileLaw(c,m,coords[i],symbols,
                    ordered?program->offset(i+1):names.size(),names.size()));
            } catch (const std::invalid_argument& e) {
                throw std::invalid_argument("Material '"+m.name+"', field '"+coords[i].field->name+"'. "+e.what());
            }
        }
        program->regions.push_back(std::move(region));
    }
    connect(*program,c,coords,ordered);
    if (materials) *materials=program->material;
    const std::shared_ptr<const Program> compiled=std::move(program);
    if (law) *law=[compiled](double t,Id cell,const Point& p,std::span<const Sample> s,
                             std::span<Response> out){ (*compiled)(cell,p,s,out,t); };
    else problem.law=[compiled](Id cell,const Point& p,std::span<const Sample> s,
                                std::span<Response> out){ (*compiled)(cell,p,s,out); };
    return problem;
}
} // namespace penta::mp
