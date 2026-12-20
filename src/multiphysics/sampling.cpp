#include "penta/adaptation.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <set>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id=std::size_t;
using Face=std::array<Id,3>;
void poll(const Check& check,Id i) {if (check && i%256==0) check();}
void require(bool ok,const char* why) {if (!ok) throw std::invalid_argument(why);}

}

std::vector<double> probeSeries(const Space& s,std::span<const double> samples,Id frames,
                                const Point& p,const Check& check) {
    require(frames && samples.size()/frames==s.points.size() && samples.size()%frames==0,
            "Invalid higher-order probe history.");
    const auto [row,b]=locate(s,p,check);
    const auto& e=s.elements.at(row);
    auto basis=evaluateSpace(e,b);
    std::vector<double> data(frames);
    for (Id i=0;i<frames;++i) {
        poll(check,i);
        for (int j=0;j<e.count;++j) data[i]+=basis.values[j]*samples[e.nodes[j]*frames+i];
        require(std::isfinite(data[i]),"Nonfinite interpolated sample.");
    }
    return data;
}

std::vector<double> traceSpace(const Space& volume,const Domain& side,std::span<const double> x,
                              bool edgeSamples,const Check& check) {
    const auto& d=volume.domain;
    require(x.size()==volume.points.size() && x.size()>=d.points.size(),"Invalid trace field.");
    auto out=trace(d,side,x.first(d.points.size()),check);
    if (!edgeSamples) return out;
    std::set<EdgeKey> edges;
    for (const auto& e:side.elements) {
        for (int i=0;i<side.corners;++i) for (int j=i+1;j<side.corners;++j) {
            EdgeKey key{side.vertices.at(e.cell.nodes[i]),side.vertices.at(e.cell.nodes[j])};
            if (key[1]<key[0]) std::swap(key[0],key[1]);
            edges.insert(key);
        }
    }
    for (auto key:edges) {
        poll(check,out.size());
        const auto it=volume.edges.find(key);
        out.push_back(it==volume.edges.end()?std::midpoint(x[d.local.at(key[0])],x[d.local.at(key[1])]):x[it->second]);
    }
    return out;
}

// Sum each one-sided face integral once. Retaining these traces avoids
// substituting a cell average for the gradient of a quadratic field.
double spaceFlux(const Domain& d,const Domain& f,std::span<const std::array<double,4>> flux,
                 const Check& check) {
    require(d.location==Entity::Region && f.location!=Entity::Region && f.dimension==d.dimension &&
            flux.size()==d.elements.size(),"Use a volume flux and a matching set of facets.");
    long double total=0;
    for (Id i=0;i<f.elements.size();++i) {
        poll(check,i);
        const auto& face=f.elements[i];
        Id row=noDomainIndex;
        for (Id parent:face.owners) if (parent<d.elementOf.size() && d.elementOf[parent]!=noDomainIndex) {
            require(row==noDomainIndex,"Choose one side of an internal interface.");
            row=d.elementOf[parent];
        }
        require(row!=noDomainIndex,"Selected face is not on this support.");
        const auto& el=d.elements.at(row);
        int opposite=-1;
        for (int j=0;j<d.corners;++j) {
            Id v=d.vertices.at(el.cell.nodes[j]);
            if (v>=f.local.size() || std::find(face.cell.nodes.begin(),face.cell.nodes.begin()+f.corners,
                    f.local[v])==face.cell.nodes.begin()+f.corners) {
                require(opposite<0,"Incompatible facet connectivity.");
                opposite=j;
            }
        }
        require(opposite>=0,"Missing opposite vertex.");
        total+=flux[row][opposite];
    }
    require(std::isfinite(double(total)),"Invalid flux integral.");
    return double(total);
}

// Tessellate exposed facets in reference coordinates. A quadratic edge
// therefore has the same shape on either incident element even if its
// field is constrained to have a linear trace.
DisplayGrid sampleSpace(const Space& s,std::span<const double> x,const Check& check) {
    require(x.size()==s.points.size(),"Incorrect nodal plot data.");
    DisplayGrid out;
    std::map<Face,std::pair<Id,Face>> exterior;
    auto emit=[&](Id row,Face face,int corners) {
        const auto& e=s.elements.at(row);
        const int n=s.elements.size()<=3000?4:2;
        auto sample=[&](int i,int j) {
            Bary b{};
            b[face[0]]=double(n-i-j)/n;
            b[face[1]]=double(i)/n;
            if (corners==3) b[face[2]]=double(j)/n;
            auto q=evaluateSpace(e,b);
            double val=0;
            for (int k=0;k<e.count;++k) val+=q.values[k]*x[e.nodes[k]];
            out.points.push_back(q.point);
            out.values.push_back(val);
            return out.points.size()-1;
        };
        Id ids[5][5]{};
        for (int i=0;i<=n;++i) for (int j=0;j<=(corners==2?0:n-i);++j) ids[i][j]=sample(i,j);
        for (int i=0;i<n;++i) {
            if (corners==2) out.lines.push_back({ids[i][0],ids[i+1][0]});
            else for (int j=0;j<n-i;++j) {
                out.faces.push_back({ids[i][j],ids[i+1][j],ids[i][j+1]});
                if (i+j<n-1) out.faces.push_back({ids[i+1][j],ids[i+1][j+1],ids[i][j+1]});
            }
        }
    };
    for (Id i=0;i<s.elements.size();++i) {
        poll(check,i);
        if (s.domain.corners!=4) emit(i,{0,1,2},s.domain.corners);
        else for (Id k=0;k<4;++k) {
            Face local{k,(k+1)%4,(k+2)%4};
            if (k%2==0) std::swap(local[0],local[1]);
            const auto& e=s.elements[i];
            Face key{e.nodes[local[0]],e.nodes[local[1]],e.nodes[local[2]]};
            std::sort(key.begin(),key.end());
            auto [it,inserted]=exterior.emplace(key,std::make_pair(i,local));
            if (!inserted) exterior.erase(it);
        }
    }
    Id count=0;
    for (const auto& item:exterior) {
        poll(check,count++);
        emit(item.second.first,item.second.second,3);
    }
    require(!out.points.empty(),"No exterior geometry on this support.");
    return out;
}
} // namespace penta::mp
