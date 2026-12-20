#include <penta/scene.hpp>
#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <set>
#include <stdexcept>

namespace penta::mp::scene {
namespace {
using Face=std::array<std::size_t,3>;
Point sub(Point a,Point b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
Point advance(Point a,double t,Point b){return {a[0]+t*b[0],a[1]+t*b[1],a[2]+t*b[2]};}
Point cross(Point a,Point b){
    return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
}
double dot(Point a,Point b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
double squared(Point a){return dot(a,a);}
bool finite(Point a){return std::all_of(a.begin(),a.end(),[](double x){return std::isfinite(x);});}
void expand(Point& low,Point& high,Point a){
    for(int j=0;j<3;++j){
        low[j]=std::min(low[j],a[j]);
        high[j]=std::max(high[j],a[j]);
    }
}
void require(bool ok,const char* message){
    if(!ok)throw std::invalid_argument(message);
}
// Barycentric ray hit shared by CAD picking and field probes. Accept either
// orientation because an imported open face may be viewed from its back.
struct Hit {double x,y,t;};
std::optional<Hit> intersect(Point origin,Point ray,Point a,Point b,Point c){
    auto u=sub(b,a),v=sub(c,a),s=sub(origin,a);
    auto r=cross(ray,v),q=cross(s,u);
    const auto det=dot(u,r);
    if(std::abs(det)<=1e-14*std::sqrt(squared(u))*std::sqrt(squared(r)))return {};
    auto x=dot(s,r)/det,y=dot(ray,q)/det,t=dot(v,q)/det;
    if(!(x>=-1e-10 && y>=-1e-10 && x+y<=1+1e-10 && t>=0 && std::isfinite(t)))return {};
    return Hit{x,y,t};
}
void checkTimes(const Field& f){
    require(!f.times.empty() && std::isfinite(f.times.front()),"A field needs a finite time.");
    for(std::size_t i=1;i<f.times.size();++i)
        require(std::isfinite(f.times[i]) && f.times[i-1]<f.times[i],"Field times must increase.");
}
}

BodyScene::BodyScene(std::vector<Body> bodies,const Check& check):bodies_(std::move(bodies)){
    static constexpr std::array<int,3> palette[]{
        {74,153,197},{228,146,74},{41,167,145},{159,128,201},
        {210,104,122},{145,173,73},{88,115,177},{204,165,59}
    };
    std::set<std::string> names;
    std::map<std::pair<bool,std::string>,std::size_t> colours;
    data_.reserve(bodies_.size());
    for(const auto& b:bodies_){
        require(!b.name.empty() && names.insert(b.name).second,"CAD object names must be unique and nonempty.");
        require((b.dimension==2 || b.dimension==3) && !b.points.empty() && !b.triangles.empty(),
                "Expected a CAD face or solid with display triangles.");
        auto& d=data_.emplace_back();
        d.low=d.high=b.points.front();
        d.normals.resize(b.points.size());
        for(std::size_t i=0;i<b.points.size();++i){
            if(check && i%1024==0)check();
            require(finite(b.points[i]),"Nonfinite CAD display point.");
            expand(d.low,d.high,b.points[i]);
        }
        if(b.cadBounds) {
            const auto& box=*b.cadBounds;
            for(int axis=0;axis<3;++axis) {
                require(std::isfinite(box[axis]) && std::isfinite(box[axis+3]) &&
                        box[axis]<=box[axis+3],"Invalid CAD bounds.");
                d.low[axis]=std::min(d.low[axis],box[axis]);
                d.high[axis]=std::max(d.high[axis],box[axis+3]);
            }
        }
        if(data_.size()==1)low_=high_=d.low;
        expand(low_,high_,d.low);
        expand(low_,high_,d.high);
        const auto span=squared(sub(high_,low_));
        require(std::isfinite(span) && span>0,"Invalid CAD display extent.");
        d.dimension=b.dimension==3 || d.high[2]!=d.low[2]?3:2;
        dimension_=std::max(dimension_,d.dimension);
        if(high_[2]!=low_[2])dimension_=3;
        // An assigned material has one swatch across objects. Unassigned
        // bodies get their own swatches, even if named after a material.
        const bool assigned=!b.material.empty();
        const auto key=std::make_pair(assigned,assigned?b.material:b.name);
        auto slot=colours.emplace(key,colours.size()).first->second;
        d.colour=palette[slot%std::size(palette)];
        for(std::size_t i=0;i<b.triangles.size();++i){
            if(check && i%1024==0)check();
            const auto& f=b.triangles[i];
            for(auto v:f)require(v<b.points.size(),"CAD triangle index out of range.");
            auto a=b.points[f[0]];
            auto n=cross(sub(b.points[f[1]],a),sub(b.points[f[2]],a));
            require(squared(n)>0 && std::isfinite(squared(n)),"Degenerate CAD display triangle.");
            // Area-weighted normals smooth curved patches without averaging
            // neighbouring faces across topological seams.
            for(auto v:f)d.normals[v]=advance(d.normals[v],1,n);
        }
        for(auto& n:d.normals){
            double mag=std::sqrt(squared(n));
            if(mag>0)for(auto& u:n)u/=mag;
        }
        for(auto edge:b.edges){
            for(auto v:edge)require(v<b.points.size(),"CAD edge index out of range.");
        }
    }
}

std::pair<Point,Point> BodyScene::bounds(std::size_t index) const{
    if(index==noIndex)return {low_,high_};
    const auto& d=data_.at(index);
    return {d.low,d.high};
}
int BodyScene::dimension(std::size_t index) const{
    return index==noIndex?dimension_:data_.at(index).dimension;
}
const std::vector<Point>& BodyScene::normals(std::size_t index) const{return data_.at(index).normals;}
std::array<int,3> BodyScene::colour(std::size_t index) const{return data_.at(index).colour;}
std::optional<std::size_t> BodyScene::pick(Point origin,Point ray,std::size_t only) const{
    require(finite(origin) && finite(ray) && squared(ray)>0,"Invalid CAD selection ray.");
    require(only==noIndex || only<bodies_.size(),"Unknown isolated body.");
    std::optional<std::size_t> nearest;
    double depth=0;
    for(std::size_t i=0;i<bodies_.size();++i){
        if(only!=noIndex && i!=only)continue;
        const auto& b=bodies_[i];
        for(auto f:b.triangles){
            auto hit=intersect(origin,ray,b.points[f[0]],b.points[f[1]],b.points[f[2]]);
            if(hit && (!nearest || hit->t<=depth)){
                nearest=i;
                depth=hit->t;
            }
        }
    }
    return nearest;
}

Geometry::Geometry(Mesh m,const Check& check):mesh_(std::move(m)){
    auto& a=mesh_;
    const int d=a.dimension;
    require((d==2 || d==3) && !a.cells.empty() && !a.points.empty(),"Expected triangles or tetrahedra.");
    require(a.tags.empty() || a.tags.size()==a.faces.size(),"Wrong number of boundary tags.");
    require(a.regions.empty() || a.regions.size()==a.cells.size(),"Wrong number of domain tags.");
    if(a.regions.empty())a.regions.resize(a.cells.size(),1);
    low_=high_=a.points.front();
    for(auto p:a.points){
        require(finite(p),"Nonfinite mesh vertex.");
        expand(low_,high_,p);
    }
    struct Facet {std::size_t owner=0,count=0;};
    std::map<Face,Facet> lookup;
    for(std::size_t i=0;i<a.cells.size();++i){
        if(check && i%1024==0)check();
        const auto& c=a.cells[i];
        for(int j=0;j<=d;++j)require(c[j]<a.points.size(),"Cell vertex out of range.");
        auto edge=[&](int j,int k){return sub(a.points[c[j]],a.points[c[k]]);};
        Point n=cross(edge(1,0),edge(2,0));
        double volume=d==2?std::sqrt(squared(n))/2:std::abs(dot(n,edge(3,0)))/6;
        require(volume>0 && std::isfinite(volume),"Degenerate simplex in mesh.");
        measures_.push_back(volume);
        double lengths=0;
        for(int j=0;j<=d;++j){
            Face face{};
            int next=0;
            for(int k=0;k<=d;++k)if(j!=k)face[next++]=c[k];
            if(d==2 && face[1]<face[0])std::swap(face[0],face[1]);
            if(d==3)std::sort(face.begin(),face.end());
            auto& facet=lookup[face];
            facet.owner=i;
            ++facet.count;
            for(int k=0;k<j;++k)lengths+=squared(edge(j,k));
        }
        // Mean ratio, normalised to one on the regular simplex.
        qualities_.push_back((d==2?4*std::sqrt(3.)*volume:12*std::pow(3*volume,2./3))/lengths);
    }
    std::set<Face> supplied;
    for(auto f:a.faces){
        if(d==2){
            if(f[1]<f[0])std::swap(f[0],f[1]);
            f[2]=0;
        }else std::sort(f.begin(),f.end());
        const auto match=lookup.find(f);
        require(match!=lookup.end(),"Boundary facet is not part of a cell.");
        owners_.push_back(match->second.owner);
        supplied.insert(f);
    }
    if(a.tags.empty())a.tags.resize(a.faces.size(),0);
    // Complete a partial boundary without assigning synthetic CAD tags.
    for(auto& [face,facet]:lookup)if(facet.count==1 && !supplied.contains(face)){
        a.faces.push_back(face);
        a.tags.push_back(0);
        owners_.push_back(facet.owner);
    }
    order_.resize(a.cells.size());
    std::iota(order_.begin(),order_.end(),std::size_t{});
    split(0,order_.size(),check);
}

// Depth-first bounding volume hierarchy with a skip link for each subtree.
void Geometry::split(std::size_t first,std::size_t last,const Check& check){
    if(check && last-first>1024)check();
    const auto here=branches_.size();
    auto p=mesh_.points[mesh_.cells[order_[first]][0]];
    Branch b{p,p,first,last,0};
    for(auto i=first;i<last;++i)
        for(int k=0;k<=mesh_.dimension;++k)expand(b.lo,b.hi,mesh_.points[mesh_.cells[order_[i]][k]]);
    branches_.push_back(b);
    if(last-first>8){
        auto width=sub(b.hi,b.lo);
        int axis=int(std::max_element(width.begin(),width.end())-width.begin());
        auto center=[&](std::size_t cell){
            double s=0;
            for(int k=0;k<=mesh_.dimension;++k)s+=mesh_.points[mesh_.cells[cell][k]][axis];
            return s;
        };
        auto mid=first+(last-first)/2;
        std::nth_element(order_.begin()+first,order_.begin()+mid,order_.begin()+last,
                         [&](auto a,auto c){return center(a)<center(c);});
        split(first,mid,check);
        split(mid,last,check);
    }
    branches_[here].next=branches_.size();
}

void Geometry::validate(const Field& f) const{
    checkTimes(f);
    require(f.values.size()==f.times.size(),"Expected a scalar or magnitude frame at each time.");
    require((f.vectors.empty() && !f.displacement) || f.vectors.size()==f.times.size(),"Missing vector frames.");
    for(const auto& s:f.values){
        require(s.size()==mesh_.points.size(),"Expected one field value per vertex.");
        for(double v:s)require(std::isfinite(v),"Nonfinite field value.");
    }
    for(const auto& v:f.vectors){
        require(v.size()==mesh_.points.size(),"Expected one vector per vertex.");
        for(auto p:v)require(finite(p),"Nonfinite vector.");
    }
}

Summary Geometry::summary(std::span<const double> values,const Check& check) const{
    require(values.size()==mesh_.points.size(),"Expected one value per vertex.");
    Summary out{values[0],values[0]};
    for(double v:values){
        require(std::isfinite(v),"Nonfinite field value.");
        out.minimum=std::min(out.minimum,v);
        out.maximum=std::max(out.maximum,v);
    }
    for(std::size_t i=0;i<mesh_.cells.size();++i){
        if(check && i%1024==0)check();
        out.measure+=measures_[i];
        double sum=0;
        for(int j=0;j<=mesh_.dimension;++j)sum+=values[mesh_.cells[i][j]];
        out.integral+=sum*measures_[i]/(mesh_.dimension+1);
    }
    out.mean=out.integral/out.measure;
    return out;
}

std::vector<Triangle> Geometry::surface(const Field* field,View view,const Check& check) const{
    require(view.cut>=-1 && view.cut<=3 && std::isfinite(view.level) && std::isfinite(view.deformation),"Invalid section.");
    require(view.cut<0 || mesh_.dimension==3,"A section requires tetrahedra.");
    require(view.cut!=3 || field,"An isosurface requires a scalar field.");
    require(!view.deformation || (field && field->displacement),"Deformation requires a displacement field.");
    if(field){
        require(view.frame<field->values.size() && field->values[view.frame].size()==mesh_.points.size(),"Missing frame.");
        if(view.deformation)
            require(view.frame<field->vectors.size() && field->vectors[view.frame].size()==mesh_.points.size(),"Missing displacement.");
    }
    auto vertex=[&](std::size_t id){
        Point p=mesh_.points[id];
        if(view.deformation)p=advance(p,view.deformation,field->vectors[view.frame][id]);
        double value=field?field->values[view.frame][id]:0;
        require(finite(p) && std::isfinite(value),"Nonfinite surface vertex.");
        return Vertex{p,value,id};
    };
    std::vector<Triangle> result;
    if(view.cut<0){
        bool planar=mesh_.dimension==2;
        auto count=planar?mesh_.cells.size():mesh_.faces.size();
        result.reserve(count);
        for(std::size_t i=0;i<count;++i){
            if(check && i%1024==0)check();
            Triangle tri;
            tri.cell=planar?i:owners_[i];
            if(!planar)tri.face=i;
            for(int j=0;j<3;++j)tri.nodes[j]=vertex(planar?mesh_.cells[i][j]:mesh_.faces[i][j]);
            result.push_back(tri);
        }
        return result;
    }
    // A tetrahedron intersects a plane (or a P1 level set) in a
    // triangle or quadrilateral. Count coincident faces only once.
    std::set<Face> coincident;
    for(std::size_t i=0;i<mesh_.cells.size();++i){
        if(check && i%1024==0)check();
        std::array<Vertex,4> cell,polygon;
        std::array<double,4> sd;
        int n=0;
        for(int j=0;j<4;++j){
            cell[j]=vertex(mesh_.cells[i][j]);
            sd[j]=(view.cut==3?cell[j].value:cell[j].point[view.cut])-view.level;
            if(sd[j]==0)polygon[n++]=cell[j];
        }
        if(n==4)continue; // A constant cell has no unique level surface.
        if(n==3){
            Face key{polygon[0].index,polygon[1].index,polygon[2].index};
            std::sort(key.begin(),key.end());
            if(!coincident.insert(key).second)continue;
        }
        for(int j=0;j<4;++j)for(int k=0;k<j;++k){
            if(sd[j]==0 || sd[k]==0 || (sd[j]>0)==(sd[k]>0))continue;
            double t=sd[j]/(sd[j]-sd[k]);
            polygon[n++]={advance(cell[j].point,t,sub(cell[k].point,cell[j].point)),
                          std::lerp(cell[j].value,cell[k].value,t),noIndex};
        }
        if(n<3)continue;
        if(n==4){
            // The opposite corner shares no tetrahedron edge endpoint
            // with the first corner. Equivalently the diagonals bisect
            // the polygon into two pairs of opposite half-planes.
            auto rel=[&](int j){return sub(polygon[j].point,polygon[0].point);};
            for(int j=1;j<4;++j){
                if(dot(cross(rel(j),rel(j%3+1)),cross(rel(j),rel((j+1)%3+1)))<0){
                    std::swap(polygon[2],polygon[j]);
                    break;
                }
            }
        }
        for(int j=1;j<n-1;++j)
            result.push_back({{polygon[0],polygon[j],polygon[j+1]},i,noIndex});
    }
    return result;
}

std::optional<Pick> Geometry::pick(std::span<const Triangle> triangles,Point origin,Point ray,
                                   const std::string& kind) const{
    require(finite(origin) && finite(ray) && squared(ray)>0,"Invalid selection ray.");
    require(kind=="probe" || kind=="boundary" || kind=="region" || kind=="vertex" || kind=="edge","Unknown selection mode.");
    const Triangle* hit=nullptr;
    double depth=0;
    Pick out{kind};
    for(const auto& tri:triangles){
        auto [a,b,c]=tri.nodes;
        auto contact=intersect(origin,ray,a.point,b.point,c.point);
        if(!contact || (hit && contact->t>=depth))continue;
        auto [x,y,t]=*contact;
        hit=&tri;
        depth=t;
        out.point=advance(origin,t,ray);
        out.value=(1-x-y)*a.value+x*b.value+y*c.value;
    }
    if(!hit || hit->cell>=mesh_.cells.size())return {};
    out.index=hit->cell;
    out.tag=mesh_.regions[out.index];
    out.low=out.high=out.point;
    if(kind=="probe")return out;
    if(kind=="region"){
        const auto& cell=mesh_.cells[out.index];
        out.low=out.high=mesh_.points[cell[0]];
        for(int i=1;i<=mesh_.dimension;++i)expand(out.low,out.high,mesh_.points[cell[i]]);
        return out;
    }
    if(kind=="boundary" && mesh_.dimension==3){
        if(hit->face>=mesh_.faces.size())return {};
        out.index=hit->face;
        out.tag=mesh_.tags[out.index];
        const auto& face=mesh_.faces[out.index];
        out.low=out.high=mesh_.points[face[0]];
        for(auto id:face)expand(out.low,out.high,mesh_.points[id]);
        return out;
    }
    double best=-1;
    auto snap=[&](Vertex a,Vertex b,std::size_t id,int tag){
        Point e=sub(b.point,a.point);
        double frac=squared(e)>0?std::clamp(dot(sub(advance(origin,depth,ray),a.point),e)/squared(e),0.,1.):0;
        auto p=advance(a.point,frac,e);
        double dist=squared(sub(p,advance(origin,depth,ray)));
        if(best>=0 && dist>=best)return;
        best=dist;
        out.point=p;
        out.value=std::lerp(a.value,b.value,frac);
        out.index=id;
        out.tag=tag;
        out.low=out.high=mesh_.points[a.index];
        expand(out.low,out.high,mesh_.points[b.index]);
    };
    if(kind=="boundary"){
        // A boundary selection snaps to a tagged boundary segment,
        // never an internal edge of a triangle.
        std::vector<const Vertex*> displayed(mesh_.points.size(),nullptr);
        for(const auto& t:triangles)for(const auto& v:t.nodes)
            if(v.index<displayed.size())displayed[v.index]=&v;
        for(std::size_t i=0;i<mesh_.faces.size();++i){
            auto face=mesh_.faces[i];
            auto a=displayed[face[0]],b=displayed[face[1]];
            if(a && b)snap(*a,*b,i,mesh_.tags[i]);
        }
    }else for(int i=0;i<3;++i){
        auto a=hit->nodes[i],b=kind=="vertex"?a:hit->nodes[(i+1)%3];
        if(a.index>=mesh_.points.size() || b.index>=mesh_.points.size())continue;
        // Edge identifiers are canonical ordered pairs packed by row.
        auto id=kind=="vertex"?a.index:std::min(a.index,b.index)*mesh_.points.size()+std::max(a.index,b.index);
        snap(a,b,id,0);
    }
    return best<0?std::optional<Pick>{}:out;
}

std::vector<Point> Geometry::trace(const Field& f,Point seed,std::size_t frame,bool path,
                                    std::size_t steps,const Check& check) const{
    checkTimes(f);
    require(frame<f.times.size() && f.vectors.size()==f.times.size(),"A trace needs vector frames.");
    require(steps && steps<=1000000 && finite(seed),"Invalid trace seed or step count.");
    for(const auto& v:f.vectors)require(v.size()==mesh_.points.size(),"Wrong vector dimension.");
    const double span=std::sqrt(squared(sub(high_,low_)));
    const double tolerance=span*1e-10;
    auto sample=[&](Point p,double t)->std::optional<Point>{
        std::size_t j=frame,k=frame;
        double alpha=0;
        if(path && frame){
            k=std::min<std::size_t>(frame,std::upper_bound(f.times.begin(),f.times.end(),t)-f.times.begin());
            j=k-1;
            alpha=(t-f.times[j])/(f.times[k]-f.times[j]);
        }
        for(std::size_t node=0;node<branches_.size();){
            const auto& box=branches_[node];
            bool inside=true;
            for(int a=0;a<3;++a)if(p[a]<box.lo[a]-tolerance || p[a]>box.hi[a]+tolerance)inside=false;
            if(!inside){node=box.next;continue;}
            ++node;
            if(box.next!=node)continue;
            for(std::size_t i=box.first;i<box.last;++i){
                const auto& cell=mesh_.cells[order_[i]];
                auto fromBase=[&](Point x){return sub(x,mesh_.points[cell[0]]);};
                auto x=fromBase(p),u=fromBase(mesh_.points[cell[1]]),v=fromBase(mesh_.points[cell[2]]);
                auto n=cross(u,v),w=mesh_.dimension==3?fromBase(mesh_.points[cell[3]]):n;
                double det=dot(n,w);
                if(mesh_.dimension==2 && std::abs(dot(x,n))>tolerance*std::sqrt(det))continue;
                std::array<double,4> c{0,dot(x,cross(v,w))/det,dot(x,cross(w,u))/det,0};
                if(mesh_.dimension==3)c[3]=dot(n,x)/det;
                c[0]=1-c[1]-c[2]-c[3];
                if(*std::min_element(c.begin(),c.end())< -1e-9)continue;
                Point r{};
                for(int a=0;a<=mesh_.dimension;++a){
                    auto id=cell[a];
                    r=advance(r,c[a]*(1-alpha),f.vectors[j][id]);
                    r=advance(r,c[a]*alpha,f.vectors[k][id]);
                }
                require(finite(r),"Nonfinite vector in trace.");
                if(!path && squared(r)>0)r=advance({},1/std::sqrt(squared(r)),r);
                return r;
            }
        }
        return {};
    };
    // Midpoint integration. Pathline steps end at frame boundaries, so
    // time interpolation does not skip a short supplied interval.
    std::vector<Point> result;
    double t=f.times.front();
    auto v=sample(seed,t);
    if(!v)return result;
    result.push_back(seed);
    double h=path?(f.times[frame]-t)/double(steps):span/90;
    if(h==0)return result;
    for(std::size_t i=0;i<steps+(path?frame:0);++i){
        if(check && i%64==0)check();
        double dt=h;
        if(path){
            if(t>=f.times[frame])break;
            dt=std::min(h,*std::upper_bound(f.times.begin(),f.times.end(),t)-t);
        }else if(squared(*v)==0)break;
        auto mid=sample(advance(seed,dt/2,*v),t+dt/2);
        if(!mid)break;
        seed=advance(seed,dt,*mid);
        t=std::min(t+dt,f.times[frame]);
        v=sample(seed,t);
        if(!v)break;
        result.push_back(seed);
    }
    return result;
}
} // namespace penta::mp::scene
