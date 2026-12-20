#include "weak_runtime.hpp"
#include <penta/weak_study.hpp>
#include <penta/verification.hpp>
#include <penta/material_laws.hpp>
#include <algorithm>
#include <numeric>
#include <limits>
#include <cmath>
#include <stdexcept>
#include <sstream>
#include <iomanip>
#include <locale>
#include <set>

namespace penta::runtime::weak {
using namespace mp;
using motion::Data;
using motion::Table;
using Id=std::size_t;
using Vec=std::vector<double>;
namespace {
void need(bool condition,const std::string& detail) {
    if(!condition) throw std::invalid_argument(detail);
}
std::string text(const Data& d,const std::string& k,std::string fallback={}) {
    need(!d.scalar.contains(k) && !d.tables.contains(k),"Expected text for "+k);
    return d.text.contains(k)?d.text.at(k):fallback;
}
double number(const Data& d,const std::string& k,double fallback=0) {
    need(!d.text.contains(k) && !d.tables.contains(k),"Expected scalar for "+k);
    return d.scalar.contains(k)?d.scalar.at(k):fallback;
}
Id index(const Data& d,const std::string& k,Id fallback,Id max) {
    const double n=number(d,k,double(fallback));
    need(n>=1 && n<=double(max) && std::floor(n)==n,"Invalid integer for "+k);
    return Id(n);
}
bool flag(const Data& d,const std::string& k) {
    double v=number(d,k);
    need(v==0 || v==1,"Expected a flag for "+k);
    return v!=0;
}
Vec list(const Data& d,const std::string& k) {
    need(!d.text.contains(k),"Expected numeric data for "+k);
    if(d.scalar.contains(k)) return {d.scalar.at(k)};
    return d.tables.contains(k)?d.tables.at(k).values:Vec{};
}
std::string literal(double value) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out<<std::setprecision(17)<<value;
    return out.str();
}
std::string formula(const Data& d,const std::string& k,std::string fallback={}) {
    return d.scalar.contains(k)?literal(d.scalar.at(k)):text(d,k,fallback);
}
Entity where(const Data& d,const std::string& fallback="region") {
    const auto s=text(d,"location",fallback);
    if(s=="boundary") return Entity::Boundary;
    if(s=="interface") return Entity::Interface;
    if(s=="region") return Entity::Region;
    if(s=="vertex") return Entity::Vertex;
    throw std::invalid_argument("Expected a region, boundary or interface.");
}
std::vector<std::string> coordinates(std::string names,Id n) {
    std::vector<std::string> out;
    std::istringstream stream(names);
    std::string s;
    while(std::getline(stream,s,',')) {
        auto i=s.find_first_not_of(" \t");
        need(i!=std::string::npos,"Missing algebra coordinate.");
        out.push_back(s.substr(i,1+s.find_last_not_of(" \t")-i));
    }
    need(out.size()==n,"Use one field name per basis coordinate in each product argument.");
    return out;
}

void addProduct(WeakPlan& plan,const Declaration& d) {
    const auto& o=d.options;
    const Id n=index(o,"width",0,64);
    const auto results=coordinates(d.field,n),left=coordinates(d.second,n),right=coordinates(d.third,n);
    const auto& table=o.tables.at("products").values;
    const double scale=number(o,"scale",1);
    auto entry=[&](double j) {
        need(j>=0 && j<double(n) && std::floor(j)==j,"Invalid product basis index.");
        return Id(j);
    };
    std::vector<std::string> laws(n,"0");
    for(Id i=0;i<table.size();i+=4) {
        auto& s=laws.at(entry(table[i+2]));
        s+="+("+literal(scale*table[i+3])+")*"+left.at(entry(table[i]))+"*"+right.at(entry(table[i+1]));
        need(s.size()<=4096,"Split large ordered product terms into shorter expressions.");
    }
    for(Id i=0;i<n;++i)
        plan.terms.push_back({results[i],laws[i],{},where(o),text(o,"selection")});
}
void addLaw(WeakPlan& plan,const Declaration& d) {
    const auto& o=d.options;
    MaterialLaw law;
    law.name=d.field;
    law.unit=text(o,"unit","1");
    law.formula=formula(o,"formula");
    law.values=list(o,"values"); law.samples=list(o,"samples"); law.temperatures=list(o,"temperatures");
    law.temperatureUnit=text(o,"temperature_unit","K");
    law.extrapolation=text(o,"extrapolation","error");
    law.interpolation=text(o,"interpolation","linear");
    const auto input=text(o,"input");
    const auto unit=text(o,"expected_unit",law.unit);
    need(parseUnit(unit).scale==1,"Use coherent SI for expected_unit.");
    scaleToSI(law.unit,unit);
    if(!input.empty()) {
        const auto field=std::find_if(plan.fields.begin(),plan.fields.end(),[&](const auto& f){return f.name==input;});
        need(field!=plan.fields.end(),"Material input must name a weak temperature field.");
        scaleToSI(field->unit,"K");
    }
    need(law.temperatures.empty() || !input.empty(),"A table requires a temperature input field.");
    auto library=std::make_shared<MaterialLibrary>();
    library->add(law);
    const auto width=library->width(d.field);
    const auto dim=width==4?2:3;
    for(Id i=0;i<width;++i) {
        auto name=d.field;
        if(width>1) name+="_"+std::to_string(1+i/dim)+std::to_string(1+i%dim);
        plan.properties.push_back({name,input.empty()?"t":input,
            [library,key=d.field,unit,i,variable=!input.empty()](const Point& x,double,double T){
                double slope=0;
                const double value=library->evaluate(key,unit,variable?T:300,x,&slope,i);
                return std::pair{value,variable?slope:0.};
            }});
    }
}
void lower(WeakStudy& study,Input& in) {
    const auto& o=in.settings;
    const std::set<std::string> keys{"method","preconditioner","tolerance","absolute_tolerance","max_iterations",
        "linear_tolerance","max_linear_iterations","degree","times","adaptive","atol","rtol","max_steps",
        "continuation","parameters","sensitivity","increment","check_tangent"};
    auto validate=[&](const auto& map) {
        for(const auto& [k,v]:map) need(keys.contains(k),"Unknown weak study option "+k);
    };
    validate(o.text); validate(o.scalar); validate(o.tables);
    auto& plan=study.solver;
    plan.method=text(o,"method","newton");
    plan.preconditioner=text(o,"preconditioner","auto");
    plan.tolerance=number(o,"tolerance",plan.tolerance);
    plan.absoluteTolerance=number(o,"absolute_tolerance",plan.absoluteTolerance);
    plan.maxIterations=index(o,"max_iterations",plan.maxIterations,1000);
    plan.limits.tolerance=number(o,"linear_tolerance",plan.limits.tolerance);
    plan.limits.maxIterations=index(o,"max_linear_iterations",plan.limits.maxIterations,100000);
    plan.linearBackend=std::move(in.backend);
    study.times=list(o,"times");
    study.adaptive=flag(o,"adaptive");
    study.atol=number(o,"atol",study.atol); study.rtol=number(o,"rtol",study.rtol);
    study.maxSteps=index(o,"max_steps",study.maxSteps,100000);
    study.checkTangent=flag(o,"check_tangent");
    study.continuation=text(o,"continuation"); study.parameters=list(o,"parameters");
    study.sensitivity=text(o,"sensitivity"); study.increment=number(o,"increment");
    study.restart=std::move(in.restart);
    for(Id i=0;i<in.model.components.size();++i) {
        auto& block=study.blocks.emplace_back();
        auto& c=block.component;
        c=std::move(in.model.components[i]);
        auto& p=block.plan;
        p.degree=int(index(o,"degree",4,12)); p.parameters=c.parameters;
        for(const auto& d:in.declarations.at(i)) {
            const auto& a=d.options;
            if(d.name=="mpunknown") {
                const auto global=text(a,"location")=="global";
                p.fields.push_back({d.field,formula(a,"initial","0"),global?Entity::Region:where(a),
                                    text(a,"selection"),global,text(a,"unit","1"),text(a,"algebra")});
            } else if(d.name=="mpweak") {
                p.terms.push_back({d.field,formula(a,"value"),{formula(a,"dx"),formula(a,"dy"),formula(a,"dz")},
                                   where(a),text(a,"selection")});
            } else if(d.name=="mpessential") p.fixed.push_back({d.field,d.second,formula(a,"value"),where(a,"boundary")});
            else if(d.name=="mpweakproduct") addProduct(p,d);
            else if(d.name=="mplink")
                study.links.push_back({d.field,d.second,number(a,"rate",1),text(a,"mode","exchange"),
                                       text(a,"source_boundary"),text(a,"target_boundary")});
            else need(d.name=="mplaw","Unrecognized weak declaration.");
        }
        for(const auto& d:in.declarations.at(i)) if(d.name=="mplaw") addLaw(p,d);
    }
}
void geometry(Data& f,const Space& space) {
    const auto& dom=space.domain;
    const Id dim=dom.dimension;
    f.count["dimension"]=dim;
    auto& points=f.tables["points"];
    auto& cells=f.tables["cells"];
    points.cols=dim; cells.cols=dom.corners;
    auto& measures=f.tables["element_measures"].values;
    for(const auto& p:space.points) points.values.insert(points.values.end(),p.begin(),p.begin()+dim);
    for(const auto& e:space.elements) {
        for(int j=0;j<dom.corners;++j) cells.values.push_back(double(e.nodes[j]+1));
        measures.push_back(e.measure);
    }
}
} // namespace

Output run(Input in,const Check& check) {
    WeakStudy plan;
    lower(plan,in);
    const auto result=solveWeakStudy(plan,check);
    Output out;
    auto& diag=out.diagnostics;
    diag.text["method"]=plan.solver.method;
    diag.count["converged"]=1;
    diag.count["steps"]=result.steps;
    diag.count["rejected_steps"]=result.rejected;
    const auto& last=result.frames.back();
    diag.scalar["time"]=last.time;
    diag.scalar["residual"]=last.solve.residual;
    diag.tables["history"]={last.solve.history};
    if(!plan.times.empty()) diag.tables["times"]={plan.times};
    if(!plan.parameters.empty()) diag.tables["parameters"]={plan.parameters};
    const auto count=result.frames.size();
    Id j=0;
    for(auto& frame:result.frames) {
        diag.count["iterations"]+=frame.solve.iterations;
        diag.count["linear_iterations"]+=frame.solve.linearIterations;
        diag.tables["iterations_per_step"].values.push_back(double(frame.solve.iterations));
        if(plan.checkTangent) diag.scalar["tangent_error"]=std::max(diag.scalar["tangent_error"],frame.tangentError);
        if(!plan.links.empty()) {
            auto append=[&](const std::string& key,const Vec& v){
                auto& t=diag.tables[key]; t.cols=plan.links.size();
                t.values.insert(t.values.end(),v.begin(),v.end());
            };
            append("link_rates",frame.linkRates);
            append("link_defects",frame.linkDefects);
        }
    }
    for(const auto& block:plan.blocks) for(const auto& var:block.plan.fields) {
        if(check) check();
        auto& f=out.fields.emplace_back();
        const Id start=result.offsets[j],n=result.offsets[j+1]-start;
        f.text["component"]=block.component.name;
        f.text["field"]=var.name;
        f.text["unit"]=var.unit; f.text["algebra"]=var.algebra;
        f.text["location"]=var.global?"global":var.location==Entity::Region?"region":
                           var.location==Entity::Boundary?"boundary":"interface";
        f.count["width"]=1; f.count["order"]=1; f.count["dofs"]=n;
        const auto& space=result.spaces[j++];
        if(!var.global) geometry(f,space);
        auto slice=[&](const Vec& v){return Vec(v.begin()+start,v.begin()+start+n);};
        f.tables["values"]={slice(last.solve.values)};
        f.tables["weights"]={slice(result.weights)};
        f.tables["residuals"]={slice(last.residual)};
        if(!result.sensitivity.empty()) f.tables["sensitivity"]={slice(result.sensitivity)};
        f.scalar["measure"]=std::accumulate(result.weights.begin()+start,result.weights.begin()+start+n,0.);
        f.scalar["balance"]=std::accumulate(last.residual.begin()+start,last.residual.begin()+start+n,0.);
        auto& integrals=f.tables["integrals"].values;
        for(const auto& frame:result.frames)
            integrals.push_back(std::inner_product(result.weights.begin()+start,result.weights.begin()+start+n,
                                                   frame.solve.values.begin()+start,0.));
        f.scalar["integral"]=integrals.back();
        if(!plan.times.empty() || !plan.parameters.empty()) {
            auto& table=f.tables["samples"];
            table.cols=count;
            table.values.reserve(n*count);
            for(Id row=0;row<n;++row) for(const auto& frame:result.frames)
                table.values.push_back(frame.solve.values[start+row]);
        }
    }
    return out;
}

Data verify(const Data& d,const std::string& reference,double time,const Check& check) {
    need(d.text.contains("weak_kind") && d.tables.contains("element_measures"),"Choose a spatial field from mpweaksolve.");
    const auto& pos=d.tables.at("points");
    const auto& cells=d.tables.at("cells");
    const auto& measures=d.tables.at("element_measures").values;
    need((pos.cols==2 || pos.cols==3) && (cells.cols==pos.cols || cells.cols==pos.cols+1)
        && cells.rows()==measures.size(),"Invalid P1 data for verification.");
    Domain domain;
    domain.dimension=int(pos.cols); domain.corners=int(cells.cols);
    for(Id i=0;i<pos.rows();++i) {
        Point x{};
        std::copy_n(pos.values.begin()+i*pos.cols,pos.cols,x.begin());
        domain.points.push_back(x);
    }
    for(Id i=0;i<cells.rows();++i) {
        auto& el=domain.elements.emplace_back();
        el.measure=measures[i];
        for(Id k=0;k<cells.cols;++k) {
            const double v=cells.values[i*cells.cols+k];
            need(v>=1 && v<=double(pos.rows()) && std::floor(v)==v,"Invalid verification connectivity.");
            el.cell.nodes[k]=Id(v)-1;
        }
    }
    Expression fn(reference,{"x","y","z","t"});
    auto a=verifyField(domain,d.tables.at("values").values,[&](Point p,double t){
        return fn.evaluate(std::array{p[0],p[1],p[2],t});
    },time,check);
    Data r;
    r.scalar={{"l2_error",a.l2},{"max_error",a.maximum},{"reference_norm",a.referenceNorm},{"measure",a.measure}};
    r.text["report"]=a.json;
    r.tables["nodal_error"]={std::move(a.nodalError)};
    return r;
}
double order(std::span<const double> h,std::span<const double> e) {return convergenceOrder(h,e);}
} // namespace penta::runtime::weak
