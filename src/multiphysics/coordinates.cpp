#include "penta/assembly.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id=std::size_t;
void require(bool b,const std::string& message) {
    if (!b) throw std::invalid_argument(message);
}
void checkWidth(const Field& f) {
    const auto w=f.width;
    require(w>0 && w<=16,"Domain block width must be between 1 and 16.");
    require(f.algebra.empty()==(f.type!=FieldType::Algebra),"Supply an algebra identity for algebra fields only.");
    switch (f.type) {
    case FieldType::Real: require(w==1,"Invalid real width."); break;
    case FieldType::Complex: require(w==2,"Invalid complex width."); break;
    case FieldType::Tensor: require(Id(std::sqrt(w))*Id(std::sqrt(w))==w,"Tensor width must be square."); break;
    case FieldType::Vector: case FieldType::Algebra: break;
    default: throw std::invalid_argument("Unknown field type.");
    }
}
void coordinate(std::vector<double>& data,Id i,Id w) {
    require(data.size()<=1 || data.size()==w,"Supply a scalar or one value per coordinate.");
    if (data.size()>1) data={data[i]};
}
} // namespace

CoordinateModel expandCoordinates(const Component& c,const SystemStudy& request) {
    CoordinateModel m{c,request};
    auto& out=m.component;
    out.fields.clear(); out.conditions.clear(); out.equations.clear();
    m.study.fields.clear();
    std::map<std::string,const Field*> fields;
    for (const auto& f:c.fields)
        require(fields.emplace(f.name,&f).second,"Duplicate field '"+f.name+"'.");
    auto width=[&](const std::string& name){
        const auto it=fields.find(name);
        require(it!=fields.end(),"Unknown field '"+name+"'.");
        return it->second->width;
    };
    auto key=[&](const std::string& name,Id i) {
        if (width(name)==1) return name;
        const auto symbol=name+"_"+std::to_string(i+1);
        require(!fields.contains(symbol),"Coordinate collides with field '"+symbol+"'.");
        return symbol;
    };
    std::set<std::string> active;
    for (const auto& name:request.fields) {
        const Id w=width(name);
        require(active.insert(name).second && w && w<=16-m.study.fields.size(),
                "Use distinct fields with up to 16 real coordinates in total.");
        for (Id i=0;i<w;++i) m.study.fields.push_back(key(name,i));
    }
    for (const auto& f:c.fields) {
        if (!active.contains(f.name)) { out.fields.push_back(f); continue; }
        checkWidth(f);
        for (Id i=0;i<f.width;++i) {
            auto g=f;
            g.name=key(f.name,i);
            g.type=FieldType::Real; g.width=1; g.algebra.clear();
            if (f.width>1) {
                coordinate(g.initial,i,f.width);
                coordinate(g.capacity.values,i,f.width);
            }
            out.fields.push_back(std::move(g));
        }
    }
    for (const auto& e:c.equations) {
        const auto w=width(e.field);
        require(e.coordinate<=w,"Equation coordinate exceeds the block width.");
        if (!active.contains(e.field)) continue;
        for (Id i=0;i<w;++i) if (!e.coordinate || i+1==e.coordinate) {
            auto eq=e;
            eq.field=key(e.field,i); eq.coordinate=1;
            out.equations.push_back(std::move(eq));
        }
    }
    for (const auto& bc:c.conditions) {
        const auto w=width(bc.field);
        if (!active.contains(bc.field)) continue;
        for (Id i=0;i<w;++i) {
            auto b=bc;
            b.field=key(bc.field,i);
            coordinate(b.value.values,i,w);
            coordinate(b.coefficient.values,i,w);
            out.conditions.push_back(std::move(b));
        }
    }
    // Property names on coordinate blocks retain their explicit subscript.
    // A block-wide scalar or per-coordinate array also lowers unambiguously.
    for (auto& mat:out.materials) {
        std::vector<Property> props;
        for (const auto& property:mat.properties) {
            bool split=false;
            for (const auto& name:request.fields) if (width(name)>1)
                for (const auto* suffix:{"_source","_capacity","_diffusion"})
                    if (property.name==name+suffix) {
                        split=true;
                        for (Id j=0;j<width(name);++j) {
                            auto p=property;
                            p.name=key(name,j)+suffix;
                            coordinate(p.data.values,j,width(name));
                            props.push_back(std::move(p));
                        }
                    }
            if (!split) props.push_back(property);
        }
        mat.properties=std::move(props);
    }
    for (auto& tr:out.transfers) {
        if (!active.contains(tr.from) && !active.contains(tr.to)) continue;
        require(active.contains(tr.from) && active.contains(tr.to),"Include both transfer endpoints.");
        const auto w=width(tr.from);
        require(w==width(tr.to) && tr.coordinate<=w && (tr.coordinate || w==1),
                "Transfer requires matched widths and an explicit coordinate for a block.");
        if (w>1) {
            const auto& from=*fields.at(tr.from);
            const auto& to=*fields.at(tr.to);
            require(from.type==to.type && from.algebra==to.algebra,
                    "Coordinate transfer requires the same field type and algebra on both sides.");
        }
        const auto i=tr.coordinate?tr.coordinate-1:0;
        tr.from=key(tr.from,i); tr.to=key(tr.to,i); tr.coordinate=0;
    }
    // These laws already have their own scalar semantics.
    for (const auto& k:c.kinetics) require(width(k.field)==1,"Kinetics requires a scalar field.");
    for (const auto& r:c.reactions) for (const auto& f:r.fields)
        require(width(f)==1,"Reaction participants must be scalar.");
    return m;
}
} // namespace penta::mp
