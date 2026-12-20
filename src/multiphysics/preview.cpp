#include "penta/preview.hpp"
#include "penta/expression.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>
#include <unordered_map>

namespace penta::mp::preview {
namespace {
using builder::Step;
using namespace scene;

std::string trim(std::string_view arg) {
    const auto i=arg.find_first_not_of(" \t\r\n");
    if (i==arg.npos) return {};
    return std::string(arg.substr(i,arg.find_last_not_of(" \t\r\n")-i+1));
}
std::string literal(std::string_view expr) {
    if (expr.size()<2 || expr.front()!='"' || expr.back()!='"') return {};
    std::string value;
    for (std::size_t i=1;i+1<expr.size();++i) {
        if (expr[i]=='"') return {};
        if (expr[i]=='\\') {
            ++i;
            if (i+1>=expr.size() || (expr[i]!='\\' && expr[i]!='"')) return {};
        }
        value+=expr[i];
    }
    return value;
}
struct Table {
    std::size_t cols=0;
    std::vector<double> data;
};

// Only real scalar expressions and literal point arrays enter CAD. In
// particular, previewing an editor buffer cannot invoke a script function,
// instantiate a study, run an assertion, export a file or generate a mesh.
struct Planner {
    const Signature& signature;
    const Check& check;
    Plan out;
    std::map<std::string,std::size_t> shapes,grids,models;
    std::map<std::pair<std::string,std::string>,Material> selections;
    std::map<std::string,Table> tables;
    std::map<std::string,std::string> strings;
    std::map<std::string,double> scalars;
    std::size_t step=0;
    Planner(const Signature& sig,const Check& cancel):signature(sig),check(cancel){}

    double scalar(const std::string& arg) const {
        std::vector<std::string> names;
        std::vector<double> values;
        for (auto& [name,value]:scalars) {
            if (arg.find(name)==arg.npos) continue;
            names.push_back(name);
            values.push_back(value);
        }
        auto x=Expression(arg,names).evaluate(values);
        if (!std::isfinite(x)) throw std::invalid_argument("Expected a finite coordinate.");
        return x;
    }
    Table table(const std::string& arg) const {
        if (auto it=tables.find(arg);it!=tables.end()) return it->second;
        if (!arg.starts_with('[') || !arg.ends_with(']'))
            throw std::invalid_argument("Use a point array with comma-separated coordinates.");
        Table result;
        std::size_t start=1, cols=0;
        int nested=0;
        for (std::size_t i=1;i<arg.size();++i) {
            const auto c=arg[i];
            if (c=='(') ++nested;
            if (c==')') --nested;
            if (nested || (c!=',' && c!=';' && c!=']')) continue;
            if (result.data.size()>=30000) throw std::invalid_argument("Point array exceeds the live preview limit.");
            if (check && result.data.size()%256==0) check();
            result.data.push_back(scalar(trim(std::string_view(arg).substr(start,i-start))));
            ++cols;
            start=i+1;
            if (c==',') continue;
            if (result.cols && cols!=result.cols) throw std::invalid_argument("Coordinate rows differ in length.");
            result.cols=cols;
            cols=0;
        }
        return result;
    }
    std::size_t shape(const Step& s,unsigned depth=0) {
        if (check) check();
        if (depth>32 || out.operations.size()>=256) throw std::invalid_argument("Too many CAD operations for live preview.");
        const auto types=signature(s.call);
        if (types.empty() || types.size()!=s.args.size() || !s.options.empty())
            throw std::invalid_argument("Check the shape inputs for "+s.call+".");
        Operation op;
        op.name=s.name;
        op.call=s.call;
        op.step=step;
        for (std::size_t j=0;j<types.size();++j) {
            const auto& arg=s.args[j];
            switch (types[j]) {
            case 'r':op.numbers.push_back(scalar(arg));break;
            case 'p':{
                auto a=table(arg);
                op.points=std::move(a.data);
                op.columns=a.cols;
                break;
            }
            case 's':{
                std::size_t index;
                if (auto it=shapes.find(arg);it!=shapes.end()) index=it->second;
                else {
                    auto inner=builder::parse("record operand="+arg+";");
                    if (inner.steps.size()!=1 || !inner.steps.front().call.starts_with("cad"))
                        throw std::invalid_argument("Define the input shape "+arg+" first.");
                    index=shape(inner.steps.front(),depth+1);
                }
                op.inputs.push_back(index);
                out.operations[index].visible=false;
                break;
            }
            case 't':
                op.file=strings.contains(arg)?strings.at(arg):literal(arg);
                if (op.file.empty()) throw std::invalid_argument("Choose a CAD file to import.");
                break;
            default: throw std::invalid_argument("Unsupported CAD argument.");
            }
        }
        if (out.operations.size()>=256) throw std::invalid_argument("Too many CAD operations for live preview.");
        out.operations.push_back(std::move(op));
        return out.operations.size()-1;
    }

    void properties(const Step& s) {
        const auto& args=s.args;
        if (s.call=="mpcomponent" && args.size()>=3 && grids.contains(args[2])) models[s.name]=grids.at(args[2]);
        if (args.size()<3 || !models.contains(args[0])) return;
        if (s.call=="mpselect" && literal(args[2])=="region") {
            const auto region=literal(args[1]);
            if (region.empty()) return;
            const auto key=std::make_pair(args[0],region);
            selections.erase(key);
            Material selection;
            selection.region=region;
            for (const auto& [name,value]:s.options) {
                if (name!="box") return; // tags only acquire meaning after meshing
                auto a=table(value);
                if (a.data.size()!=6) return;
                selection.box.emplace();
                std::copy_n(a.data.begin(),6,selection.box->begin());
            }
            selections.emplace(key,selection);
        } else if (s.call=="mpmaterial") {
            const auto it=selections.find({args[0],literal(args[2])});
            const auto name=literal(args[1]);
            if (it==selections.end() || name.empty()) {
                out.notes.push_back("Use Mesh to check tag-based or computed material selections.");
                return;
            }
            auto m=it->second;
            m.name=name;
            out.operations.at(models.at(args[0])).materials.push_back(std::move(m));
        }
    }
    void visit(const Step& s) {
        const auto& name=s.name;
        if (s.call.starts_with("cad") && !signature(s.call).empty()) {
            auto i=shape(s);
            if (shapes.contains(name)) out.operations[shapes.at(name)].visible=false;
            shapes[name]=i;
        } else if (s.call=="cadmesh" && !s.args.empty()) {
            const auto& arg=s.args[0];
            if (shapes.contains(arg)) grids[name]=shapes.at(arg);
            else if (arg.starts_with("cad") && arg.find('(')!=arg.npos) {
                // Many scripts put the entire CAD construction inside cadmesh.
                // Extract only its first argument. Never evaluate the mesh size.
                auto inner=builder::parse("record operand="+arg+";");
                if (inner.steps.size()!=1 || signature(inner.steps[0].call).empty())
                    throw std::invalid_argument("Use a CAD constructor or a named shape.");
                inner.steps[0].name=name;
                grids[name]=shape(inner.steps[0]);
            }
        } else if (s.call.starts_with("mp") || s.call.starts_with("cad")) {
            try {properties(s);}
            catch (const std::invalid_argument&) {} // mesh-dependent selections have no CAD colour
            catch (const std::domain_error&) {}
        } else if (!name.empty() && (s.type=="real" || s.type=="matrix" || s.type=="string" || s.type.empty())) {
            auto expr=s.call.empty()?s.args.at(0):builder::statement(Step{"","",s.call,s.args,s.options,{}});
            if (!s.call.empty()) expr.pop_back(); // remove the statement terminator
            try {
                if (s.type=="matrix" || tables.contains(name)) tables[name]=table(expr);
                else if (s.type=="string" || strings.contains(name)) strings[name]=literal(expr);
                else if (name!="pi") scalars[name]=scalar(expr);
            } catch (const std::invalid_argument&) {scalars.erase(name);tables.erase(name);}
              catch (const std::domain_error&) {scalars.erase(name);tables.erase(name);}
        }
    }
};

void decorate(Display& out,const Operation& op,Body part,std::string label) {
    if (part.points.empty()) throw std::invalid_argument("Empty CAD body.");
    Point lo=part.points[0], hi=lo;
    for (const auto& point:part.points) for (int d=0;d<3;++d) {
        lo[d]=std::min(lo[d],point[d]);
        hi[d]=std::max(hi[d],point[d]);
    }
    if (part.cadBounds) for (int d=0;d<3;++d) {
        lo[d]=std::min(lo[d],(*part.cadBounds)[d]);
        hi[d]=std::max(hi[d],(*part.cadBounds)[d+3]);
    }
    const Material* match=nullptr;
    for (auto& m:op.materials) {
        bool inside=true;
        if (m.box) for (int d=0;d<3;++d) {
            const double eps=1e-9*std::max(1.,hi[d]-lo[d]);
            if (lo[d]<(*m.box)[d]-eps || hi[d]>(*m.box)[d+3]+eps) inside=false;
        }
        if (!inside) continue;
        if (match) {
            out.notes.push_back("Multiple materials cover "+op.name+". Check selections on the mesh.");
            match=nullptr;
            break;
        }
        match=&m;
    }
    part.name=op.name+label;
    if (match) part.material=match->name;
    out.bodies.push_back(std::move(part));
    out.steps.push_back(op.step);
}
} // namespace

Plan plan(const builder::Model& model,const Signature& signature,std::size_t stop,const scene::Check& check) {
    Planner p(signature,check);
    auto end=model.steps.size();
    if(stop<end) end=stop+1;
    while(end) {
        const auto& call=model.steps[end-1].call;
        if(call=="mpmaterial" || call=="cadmesh" || !signature(call).empty()) break;
        --end;
    }
    for (;p.step<end;++p.step) {
        if (check) check();
        const auto& s=model.steps[p.step];
        try {p.visit(s);}
        catch (const std::exception& e) {
            throw std::invalid_argument("Step "+std::to_string(p.step+1)+" ("+s.name+"): "+e.what());
        }
    }
    return std::move(p.out);
}

void append(Display& out,const Operation& op,scene::Body body,std::span<const int> parts) {
    if (parts.empty()) {decorate(out,op,std::move(body),"");return;}
    if (parts.size()!=body.triangles.size()) throw std::invalid_argument("Invalid preview partition.");
    std::map<int,std::vector<std::size_t>> groups;
    for (std::size_t i=0;i<parts.size();++i) {
        if (parts[i]<=0) throw std::invalid_argument("Non-positive CAD part.");
        groups[parts[i]].push_back(i);
    }
    if (groups.size()==1) {decorate(out,op,std::move(body),"");return;}
    if (groups.size()>1024) throw std::invalid_argument("Too many parts for the live preview.");
    std::vector<std::size_t> remap(body.points.size(),scene::noIndex);
    std::vector<std::vector<std::size_t>> edges(body.points.size());
    for (auto e:body.edges) edges.at(e[0]).push_back(e[1]);
    for (auto& [tag,rows]:groups) {
        scene::Body part;
        part.dimension=body.dimension;
        std::vector<std::size_t> used;
        for (auto i:rows) {
            auto t=body.triangles[i];
            for (auto& j:t) {
                auto& next=remap.at(j);
                if (next==scene::noIndex) {
                    next=part.points.size();
                    used.push_back(j);
                    part.points.push_back(body.points[j]);
                }
                j=next;
            }
            part.triangles.push_back(t);
        }
        for (auto j:used) for (auto k:edges[j]) if (remap.at(k)!=scene::noIndex)
            part.edges.push_back({remap[j],remap[k]});
        for (auto j:used) remap[j]=scene::noIndex;
        decorate(out,op,std::move(part)," · "+std::to_string(tag));
    }
}
} // namespace penta::mp::preview
