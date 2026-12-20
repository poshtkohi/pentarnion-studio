#include "penta/transform_edit.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <numbers>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>

namespace penta::mp::gizmo {
namespace {
using builder::Model;
using builder::Step;

void checkNumber(double x) {
    if (!std::isfinite(x) || std::abs(x)>1e12)
        throw std::invalid_argument("CAD values must be finite and within +/-1e12.");
}

std::string number(double x) {
    checkNumber(x);
    if (x==0) return "0";
    char buffer[64];
    const auto converted=std::to_chars(buffer,buffer+sizeof(buffer),x,std::chars_format::general);
    if (converted.ec!=std::errc{}) throw std::invalid_argument("Cannot format the CAD value.");
    return {buffer,converted.ptr};
}

bool shape(const Step& s) {
    return !s.name.empty() && (s.type=="record" || s.type.empty()) &&
        s.call.starts_with("cad") && s.call!="cadmesh" && s.call!="cadgroups" &&
        s.call!="cadplot" && !s.args.empty() && s.options.empty();
}

bool changed(Transform& t) {
    // Suppress roundoff from projecting the pointer back onto a handle.
    constexpr double tolerance=1e-12;
    if (t.mode==Mode::Move) {
        for (double& d:t.delta) {
            checkNumber(d);
            if (std::abs(d)<=tolerance) d=0;
        }
        return t.delta!=Point{};
    }
    for (double v:t.pivot) checkNumber(v);
    if (t.mode==Mode::Rotate) {
        for (double v:t.axis) checkNumber(v);
        if (std::hypot(t.axis[0],t.axis[1],t.axis[2])<=1e-7)
            throw std::invalid_argument("Select a nonzero rotation axis.");
        checkNumber(t.angle);
        return std::abs(std::remainder(t.angle,2*std::numbers::pi))>tolerance;
    }
    if (t.mode==Mode::Scale) {
        checkNumber(t.factor);
        if (t.factor<=1e-7)
            throw std::invalid_argument("Choose a scale factor greater than 1e-7.");
        return std::abs(t.factor-1)>tolerance;
    }
    throw std::invalid_argument("Unknown geometry transformation.");
}

// Update only literal coordinates. An expression on any affected axis
// keeps the entire original step untouched and gets a separate translation.
bool moveLiterals(Step& s, Point delta) {
    const bool shift=s.call=="cadtranslate";
    const bool planar=s.call=="cadrectangle" || s.call=="caddisk" || s.call=="cadellipse";
    if (planar && delta[2]!=0) return false;
    if (!shift && !planar && s.call!="cadbox" && s.call!="cadcylinder" &&
        s.call!="cadcone" && s.call!="cadsphere" && s.call!="cadtorus") return false;
    const std::size_t first=shift?1:0, axes=planar?2:3;
    if (s.args.size()<first+axes) throw std::invalid_argument("Missing CAD coordinates.");
    auto args=s.args;
    for (std::size_t k=0;k<axes;++k) {
        if (delta[k]==0) continue;
        auto& arg=args[first+k];
        double value=0;
        const auto end=arg.data()+arg.size();
        const auto parsed=std::from_chars(arg.data(),end,value);
        if (parsed.ec!=std::errc{} || parsed.ptr!=end) return false;
        arg=number(value+delta[k]);
    }
    s.args=std::move(args);
    return true;
}

std::size_t edit(Model& model, std::size_t index, const Transform& t, bool updateFields) {
    auto& steps=model.steps;
    std::unordered_set<std::string> names;
    for (const auto& s:steps) names.insert(s.name);
    auto fresh=[&](const std::string& stem) {
        auto name=stem;
        for (int n=2; !names.insert(name).second; ++n) name=stem+std::to_string(n);
        return name;
    };

    if (steps[index].call=="cadmesh") {
        // Lift the inline constructor before the mesh. Reparse in context
        // so an argument can still index a previously declared variable.
        auto& mesh=steps[index];
        if (mesh.args.empty()) throw std::invalid_argument("Missing CAD mesh input.");
        const auto name=fresh(mesh.name+"_shape");
        Step operand{"record",name,"",{mesh.args[0]},{},{}};
        mesh.args[0]=name;
        steps.insert(steps.begin()+index,std::move(operand));
        model=builder::parse(builder::source(model));
    }
    auto& original=steps[index];
    if (!shape(original)) throw std::invalid_argument("Select a geometry object to transform.");
    if (updateFields && t.mode==Mode::Move && moveLiterals(original,t.delta)) return index;

    // Keep the original name and declaration kind on the final result.
    // The source may be a reassignment, such as a = cadrotate(a,...).
    // In that case its RHS still needs the previous value of a.
    const std::string name=original.name, type=original.type;
    original.name=fresh(name+"_source");
    original.type="record";
    auto insert=[&](const std::string& output, const std::string& call,
                    std::vector<std::string> args) {
        Step op{output==name?type:"record",output,call,std::move(args),{},{}};
        ++index;
        steps.insert(steps.begin()+index,std::move(op));
    };
    auto translate=[&](const std::string& output,Point delta) {
        insert(output,"cadtranslate",{steps[index].name,number(delta[0]),number(delta[1]),number(delta[2])});
    };
    if (t.mode==Mode::Move) translate(name,t.delta);
    else if (t.mode==Mode::Rotate) {
        const auto& p=t.pivot;
        const auto& a=t.axis;
        insert(name,"cadrotate",{steps[index].name,number(p[0]),number(p[1]),number(p[2]),
               number(a[0]),number(a[1]),number(a[2]),number(t.angle)});
    } else if (t.pivot==Point{}) {
        insert(name,"cadscale",{steps[index].name,number(t.factor)});
    } else {
        // cadscale acts about the world origin. The two translations
        // keep the selected pivot stationary, even after editing factor.
        translate(fresh(name+"_centred"),{-t.pivot[0],-t.pivot[1],-t.pivot[2]});
        insert(fresh(name+"_scaled"),"cadscale",{steps[index].name,number(t.factor)});
        translate(name,t.pivot);
    }
    return index;
}

// Only literal numbers are safe to use in a placement. Treat a formula,
// including a parenthesised number, as author-owned source.
bool literal(std::string_view s,double& value) {
    if (s.empty()) return false;
    const auto end=s.data()+s.size();
    const auto read=std::from_chars(s.data(),end,value);
    return read.ec==std::errc{} && read.ptr==end && std::isfinite(value) && std::abs(value)<=1e12;
}

bool xyPrimitive(const Step& s) {
    return s.call=="cadrectangle" || s.call=="caddisk" || s.call=="cadellipse" || s.call=="cadpolygon";
}

std::optional<Point> anchor(const Step& s) {
    const bool xy=xyPrimitive(s) && s.call!="cadpolygon";
    if (!xy && s.call!="cadbox" && s.call!="cadcylinder" && s.call!="cadcone" &&
        s.call!="cadsphere" && s.call!="cadtorus") return {};
    Point p{};
    for (std::size_t i=0;i<(xy?2u:3u);++i)
        if (s.args.size()<=i || !literal(s.args[i],p[i])) return {};
    return p;
}

double norm(Point p) {return std::hypot(p[0],p[1],p[2]);}

std::optional<Transform> operation(const Step& s) {
    Transform t;
    if (s.call=="cadtranslate" && s.args.size()==4) {
        for (int i=0;i<3;++i) if (!literal(s.args[i+1],t.delta[i])) return {};
    } else if (s.call=="cadrotate" && s.args.size()==8) {
        t.mode=Mode::Rotate;
        for (int i=0;i<3;++i)
            if (!literal(s.args[i+1],t.pivot[i]) || !literal(s.args[i+4],t.axis[i])) return {};
        if (!literal(s.args[7],t.angle) || norm(t.axis)<=1e-7) return {};
    } else if (s.call=="cadscale" && s.args.size()==2) {
        t.mode=Mode::Scale;
        if (!literal(s.args[1],t.factor) || t.factor<=1e-7) return {};
    } else return {};
    return t;
}

// Count complete variable references in expressions, including nested
// arguments and option values. Text, member names and comments are inert.
struct Usage {
    std::size_t declarations=0,references=0;
    bool planar=false;
};
using UsageMap=std::unordered_map<std::string_view,Usage>;
void references(UsageMap& uses,std::string_view text) {
    auto letter=[](char c){return (c>='a' && c<='z') || (c>='A' && c<='Z') || c=='_';};
    bool field=false;
    for (std::size_t i=0;i<text.size();) {
        const char c=text[i++];
        if (c==' ' || c=='\n' || c=='\r' || c=='\t') continue;
        if (c=='"') {
            while (i<text.size()) {
                char ch=text[i++];
                if (ch=='"') break;
                if (ch=='\\' && i<text.size()) ++i;
            }
        } else if (letter(c)) {
            const auto start=i-1;
            while (i<text.size() && (letter(text[i]) || (text[i]>='0' && text[i]<='9'))) ++i;
            if (!field) ++uses[text.substr(start,i-start)].references;
        }
        field=c=='.';
    }
}

// Infer XY geometry without evaluating a user's expressions. A 3D
// transform that lifts a planar face can be edited in all dimensions.
bool planarStep(const Step& s,const UsageMap& uses) {
    if (xyPrimitive(s)) return true;
    auto flat=[&](std::size_t i) {
        if (i>=s.args.size()) return false;
        auto it=uses.find(s.args[i]);
        return it!=uses.end() && it->second.planar;
    };
    if (!flat(0)) return false;
    if (s.call=="cadunion" || s.call=="cadintersect" || s.call=="caddifference" ||
        s.call=="cadfragment") return flat(1);
    if (s.call=="cadscale") return true;
    double v;
    if (s.call=="cadtranslate" && s.args.size()==4)
        return literal(s.args[3],v) && v==0;
    if (s.call=="cadrotate" && s.args.size()==8)
        return literal(s.args[4],v) && v==0 && literal(s.args[5],v) && v==0;
    return false;
}

bool alias(std::string_view name,std::string_view output,std::string_view role) {
    if (!name.starts_with(output)) return false;
    name.remove_prefix(output.size());
    if (!name.starts_with(role)) return false;
    name.remove_prefix(role.size());
    if (name.empty()) return true;
    unsigned n=0;
    const auto end=name.data()+name.size();
    const auto parsed=std::from_chars(name.data(),end,n);
    return parsed.ec==std::errc{} && parsed.ptr==end && name.front()!='0' && n>=2;
}

// Match the names and data flow produced by edit(). Looking back from
// the public output also recognises successive *_source2, *_centred2,
// *_scaled2 sequences generated by earlier versions of the gizmo.
bool predecessor(const Step& prior,const Step& op,std::string_view output,const UsageMap& uses) {
    if (!shape(prior) || prior.type!="record" || !op.comment.empty() ||
        op.args.empty() || op.args[0]!=prior.name || !operation(op)) return false;
    const auto& use=uses.at(prior.name);
    if (use.declarations!=1 || use.references!=1) return false;
    return alias(prior.name,output,"_source") ||
        (prior.call=="cadtranslate" && op.call=="cadscale" && alias(prior.name,output,"_centred")) ||
        (prior.call=="cadscale" && op.call=="cadtranslate" && alias(prior.name,output,"_scaled"));
}

// Unit quaternions compose in world order. Keeping all four components
// until the end avoids unstable intermediate axis choices at 0 and pi.
struct Rotation {
    double w=1;
    Point v{};
};
Rotation rotation(Point a,double angle) {
    const double k=std::sin(angle/2)/norm(a);
    return {std::cos(angle/2),{a[0]*k,a[1]*k,a[2]*k}};
}
Rotation compose(Rotation a,Rotation b) {
    Rotation c;
    c.w=a.w*b.w;
    for (int i=0;i<3;++i) {
        const int j=(i+1)%3,k=(i+2)%3;
        c.w-=a.v[i]*b.v[i];
        c.v[i]=a.w*b.v[i]+b.w*a.v[i]+a.v[j]*b.v[k]-a.v[k]*b.v[j];
    }
    return c;
}
void axisAngle(Rotation r,Point& axis,double& angle,bool planar) {
    const double s=norm(r.v);
    axis={0,0,1};
    angle=0;
    if (s<=5e-13) return;
    const double sign=r.w<0?-1:1;
    angle=2*std::atan2(s,std::abs(r.w));
    if (planar) angle=std::copysign(angle,r.v[2]*sign);
    else for (int i=0;i<3;++i) axis[i]=sign*r.v[i]/s;
}

Placement combined(const Model& m,std::size_t first,std::size_t last,bool planar) {
    Placement p;
    p.position=anchor(m.steps[first]).value_or(Point{});
    p.planar=planar;
    Rotation r;
    for (auto i=first+1;i<=last;++i) {
        const auto t=operation(m.steps[i]).value();
        p.position=gizmo::apply(t,p.position);
        if (t.mode==Mode::Rotate) r=compose(rotation(t.axis,t.angle),r);
        if (t.mode==Mode::Scale) p.factor*=t.factor;
    }
    axisAngle(r,p.axis,p.angle,planar);
    return p;
}
} // namespace

std::size_t commit(builder::Model& model,std::size_t index,const Transform& transform) {
    if (index>=model.steps.size()) throw std::invalid_argument("Select a geometry step.");
    Transform t=transform;
    if (!changed(t)) return index;
    Model edited=model;
    // A formula-based origin or an explicit Translate has its own design
    // parameters. Moving that object must change its displayed placement,
    // even when the particular axis being dragged has a literal value.
    bool updateFields=true;
    if (t.mode==Mode::Move && usesOrigin(model.steps[index])) {
        for (const auto& group:bodyGroups(model))
            if (group.last==index && group.first==index) { updateFields=false; break; }
    }
    const auto focus=edit(edited,index,t,updateFields);
    model=builder::parse(builder::source(edited));
    return focus;
}

bool usesOrigin(const Step& base) {
    return !anchor(base).has_value();
}

std::vector<BodyGroup> bodyGroups(const Model& model) {
    const auto& steps=model.steps;
    UsageMap uses;
    std::vector<bool> planar;
    planar.reserve(steps.size());
    for (const auto& s:steps) {
        for (const auto& arg:s.args) references(uses,arg);
        for (const auto& option:s.options) references(uses,option.second);
        planar.push_back(planarStep(s,uses));
        if (!s.name.empty()) {
            auto& use=uses[s.name];
            ++use.declarations;
            use.planar=planar.back();
        }
    }
    std::vector<BodyGroup> groups;
    for (std::size_t end=steps.size();end>0;) {
        const auto last=--end;
        const auto& s=steps[last];
        if (!shape(s)) continue;
        auto first=last;
        while (first>0 && predecessor(steps[first-1],steps[first],s.name,uses)) --first;
        // Never fold a broken partial pivot sandwich.
        if (first<last && !alias(steps[first].name,s.name,"_source")) first=last;
        auto p=combined(model,first,last,planar[last]);
        if (first<last && (!std::isfinite(norm(p.position)) || !std::isfinite(p.factor) || p.factor<=0)) {
            first=last;
            p=combined(model,first,last,planar[last]);
        }
        groups.push_back({first,last,p});
        end=first;
    }
    std::reverse(groups.begin(),groups.end());
    return groups;
}

std::size_t setPlacement(Model& model,const BodyGroup& group,const Placement& target) {
    auto groups=bodyGroups(model);
    auto it=std::find_if(groups.begin(),groups.end(),[&](const BodyGroup& g) {
        return g.first==group.first && g.last==group.last;
    });
    if (it==groups.end()) throw std::invalid_argument("Select the body again after changing its geometry.");
    const auto& old=it->placement;
    for (double v:target.position) checkNumber(v);
    for (double v:target.axis) checkNumber(v);
    checkNumber(target.angle);
    checkNumber(target.factor);
    if (norm(target.axis)<=1e-7) throw std::invalid_argument("Select a nonzero rotation axis.");
    if (target.factor<=0) throw std::invalid_argument("Use a positive scale factor.");
    if (old.planar && (target.position[2]!=old.position[2] || target.axis[0]!=0 || target.axis[1]!=0))
        throw std::invalid_argument("A planar body moves in XY and rotates about Z.");

    // Apply the world rotation R_requested * inverse(R_current), then
    // the relative scale about the same point. Translation is last.
    Transform turn,scale,move;
    turn.mode=Mode::Rotate;
    turn.pivot=scale.pivot=old.position;
    auto correction=compose(rotation(target.axis,target.angle),rotation(old.axis,-old.angle));
    axisAngle(correction,turn.axis,turn.angle,old.planar);
    scale.mode=Mode::Scale;
    scale.factor=target.factor/old.factor;
    for (int j=0;j<3;++j) move.delta[j]=target.position[j]-old.position[j];

    Model next=model;
    std::size_t index=group.last;
    for (auto t:{turn,scale,move}) {
        if (!changed(t)) continue;
        // A formula-based or explicit operation's reference point is
        // its local origin. Keep even the literal parts of its inputs.
        const bool updateFields=index!=group.first || !usesOrigin(next.steps[index]);
        index=edit(next,index,t,updateFields);
    }
    if (next!=model) model=builder::parse(builder::source(next));
    return index;
}
} // namespace penta::mp::gizmo
