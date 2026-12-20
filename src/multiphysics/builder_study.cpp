#include "penta/builder_study.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <iomanip>
#include <stdexcept>

namespace penta::mp::builder {
using namespace scene;
double Table::at(std::size_t r,std::size_t c) const {
    if (!columns || data.size()/columns!=rows || data.size()%columns || r>=rows || c>=columns)
        throw std::invalid_argument("Inconsistent matrix in model result.");
    return data.at(r*columns+c);
}

Request prepare(const Model& model,bool meshOnly,bool includeChecks) {
    Request request;
    std::size_t stop=0;
    for (const auto& step:model.steps) {
        request.program.steps.push_back(step);
        if (step.call=="cadmesh") {
            request.grid=step.name;
            if (meshOnly) stop=request.program.steps.size();
        }
        if (!meshOnly && (step.call=="mpsolve" || step.call=="mpweaksolve" || step.call=="mpsweep" ||
                          step.call=="mpions" || step.call=="mpmembrane" || step.call=="mpcell")) {
            request.solution=step.name;
            stop=request.program.steps.size();
        }
    }
    if (meshOnly) {
        if (!stop) throw std::invalid_argument("Add a shape and a mesh before building.");
    } else if (request.solution.empty())
        throw std::invalid_argument("Add a solve, cellular study or parameter sweep before solving.");
    if (meshOnly || !includeChecks) request.program.steps.resize(stop);
    // The executable prefix keeps expressions and dependencies in source order.
    return request;
}

namespace {
std::string box(const Pick& p,double h) {
    std::ostringstream s;
    s.imbue(std::locale::classic());
    s << std::setprecision(17) << '[';
    bool first=true;
    for (bool high:{false,true}) for (int i=0;i<3;++i) {
        double x=high?p.high[i]:p.low[i];
        if (!std::isfinite(x)) throw std::invalid_argument("Nonfinite selection.");
        if (!first) s << ',';
        first=false;
        s << x+(high?h:-h);
    }
    if (h) s << ',' << h;
    return s.str()+"]";
}
std::size_t index(double x,std::size_t bound) {
    if (!(x>=1 && x<=double(bound)) || std::floor(x)!=x)
        throw std::invalid_argument("Invalid mesh index or tag.");
    return static_cast<std::size_t>(x)-1;
}
int tag(double x) {return static_cast<int>(index(x,2147483647)+1);}
}

void refine(Step& mesh,const Pick& p,double h) {
    if (mesh.call!="cadmesh" || !std::isfinite(h) || h<=0)
        throw std::invalid_argument("Choose a positive local mesh size.");
    auto value=box(p,h);
    for (auto& [key,arg]:mesh.options) if (key=="refine_box") {arg=value;return;}
    mesh.options.emplace_back("refine_box",value);
}
Step selection(const Model& prefix,const Pick& p) {
    if (p.kind!="region" && p.kind!="boundary" && p.kind!="edge" && p.kind!="vertex")
        throw std::invalid_argument("Choose a mesh entity first.");
    Step s=preset(p.kind,prefix);
    if (p.tag>0 && (p.kind=="boundary" || p.kind=="region"))
        s.options={{"tags","["+std::to_string(p.tag)+"]"}};
    else s.options={{"box",box(p,0)}};
    return s;
}

Study inspect(const Request& request,const Reader& r) {
    Study out;
    const bool solved=!request.solution.empty();
    const auto base=(solved?request.solution:request.grid)+".";
    auto points=r.table(base+(solved?"points":"vertices"));
    auto cells=r.table(base+"cells");
    auto regions=r.table(base+"regions");
    const auto d=points.columns;
    if ((d!=2 && d!=3) || cells.columns!=d+1 || !cells.rows || !points.rows)
        throw std::invalid_argument("The viewer requires a triangle or tetrahedron volume field. Run File for other result layouts.");
    auto& mesh=out.mesh;
    mesh.dimension=int(d);
    // Some P2 fields append edge points after the original corner nodes.
    std::size_t n=0;
    for (std::size_t i=0;i<cells.rows;++i) {
        auto& c=mesh.cells.emplace_back();
        for (std::size_t j=0;j<=d;++j) {
            c[j]=index(cells.at(i,j),points.rows);
            n=std::max(n,c[j]+1);
        }
        mesh.regions.push_back(regions.rows?tag(regions.at(i)):1);
    }
    for (std::size_t i=0;i<n;++i) {
        auto& p=mesh.points.emplace_back();
        for (std::size_t j=0;j<d;++j) p[j]=points.at(i,j);
    }
    if (points.rows>n) out.notes.emplace_back("Quadratic field displayed by linear interpolation of corner samples.");
    if (!solved) {
        const auto faces=r.table(base+"boundary");
        for (std::size_t i=0;i<faces.rows;++i) {
            auto& face=mesh.faces.emplace_back();
            for (std::size_t j=0;j<d;++j) face[j]=index(faces.at(i,j),n);
            mesh.tags.push_back(tag(faces.at(i,d)));
        }
        return out;
    }
    const auto times=r.table(base+"times").data;
    const bool transientFlow=!r.keys(base+"flow_frames").empty();
    auto names=r.keys(base+"solutions");
    if (names.empty()) names.emplace_back();
    for (const auto& key:names) {
        const auto path=key.empty()?base:base+"solutions."+key+".";
        auto label=r.text(path+"field");
        if (label.empty()) label=key.empty()?request.solution:key;
        const auto unit=r.text(path+"unit");
        const auto fields=r.keys(path.substr(0,path.size()-1));
        auto has=[&](const char* name){return std::find(fields.begin(),fields.end(),name)!=fields.end();};
        const bool velocity=has("velocity"),displacement=has("displacement");
        const auto nodes=r.table(path+"points");
        if (nodes.columns!=d || nodes.rows<n || nodes.data.size()<n*d || !std::equal(points.data.begin(),points.data.begin()+n*d,nodes.data.begin())) {
            out.notes.push_back(label+" has a separate mesh. Use mpplot for this field.");
            continue;
        }
        const auto values=r.table(path+"values");
        const bool vector=(velocity || displacement) && values.columns==d;
        if (!values.columns || values.rows<n) continue;
        const auto samples=r.table(path+"samples");
        const bool timed=!times.empty() && (transientFlow || samples.rows);
        const std::size_t frames=timed?times.size():1;
        if (samples.rows && (samples.rows<n || samples.columns!=frames*values.columns))
            throw std::invalid_argument("Field samples do not match their time axis.");
        if (n>8000000/frames/values.columns) throw std::length_error("Reduce the number of displayed samples.");
        const auto start=out.fields.size();
        const auto count=(vector?1:values.columns)+(velocity?1:0);
        for (std::size_t c=0;c<count;++c) {
            auto& f=out.fields.emplace_back();
            f.name=velocity && c?"Pressure":label;
            if (!vector && count>1) f.name+=" ["+std::to_string(c)+"]";
            f.unit=velocity && c?"Pa":unit;
            f.displacement=displacement;
            f.times=timed?times:std::vector<double>{0};
        }
        for (std::size_t k=0;k<frames;++k) {
            const auto slot=transientFlow?base+"flow_frames.frame"+std::to_string(k+1)+"."+key+".":path;
            Table history;
            if (transientFlow) history=r.table(slot+"values");
            const auto& data=transientFlow?history:samples.rows?samples:values;
            const auto first=samples.rows?k*values.columns:0;
            if (vector) {
                auto& f=out.fields[start];
                auto& magnitude=f.values.emplace_back(n);
                auto& v=f.vectors.emplace_back(n);
                for (std::size_t i=0;i<n;++i) {
                    for (std::size_t j=0;j<d;++j) v[i][j]=data.at(i,first+j);
                    magnitude[i]=std::hypot(v[i][0],v[i][1],v[i][2]);
                }
                if (velocity) {
                    auto pressure=r.table(slot+"pressure");
                    auto& dst=out.fields[start+1].values.emplace_back(n);
                    for (std::size_t i=0;i<n;++i) dst[i]=pressure.at(i);
                }
            } else for (std::size_t c=0;c<count;++c) {
                auto& dst=out.fields[start+c].values.emplace_back(n);
                for (std::size_t i=0;i<n;++i) dst[i]=data.at(i,first+c);
            }
        }
    }
    if (out.fields.empty()) throw std::invalid_argument("No supported nodal fields. Use Run File to inspect the solution.");
    if (r.table(base+"table").rows) out.notes.push_back("Showing the last parameter point of the sweep.");
    return out;
}
} // namespace penta::mp::builder
