#include "penta/observables.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id = std::size_t;

void poll(const Check& check,Id i) {
    if (check && i%1024==0) check();
}

void require(bool ok,const char* diagnostic) {
    if (!ok) throw std::invalid_argument(diagnostic);
}

double finite(long double value) {
    const auto x = static_cast<double>(value);
    require(std::isfinite(x),"Nonfinite observable.");
    return x;
}

// Compensate when nearly cancelling positive and negative fluxes or
// nodal contributions are summed over large meshes.
struct Sum {
    long double value=0, correction=0;
    void add(long double x) {
        const auto next = value+x;
        correction += std::abs(value)>=std::abs(x) ? (value-next)+x : (x-next)+value;
        value = next;
    }
    long double result() const { return value+correction; }
};

void validate(const Domain& d) {
    require((d.dimension==2 || d.dimension==3) &&
            (d.location==Entity::Region || d.location==Entity::Boundary || d.location==Entity::Interface) &&
            d.corners==d.dimension+(d.location==Entity::Region ? 1 : 0) &&
            !d.points.empty() && !d.elements.empty() && d.measure>0 && std::isfinite(d.measure),
            "Invalid observable domain.");
}

void nodal(const Domain& d,std::span<const double> values,const Check& check) {
    validate(d);
    require(values.size()==d.points.size(),"Expected one scalar per domain point.");
    for (Id i=0; i<values.size(); ++i) {
        poll(check,i);
        require(std::isfinite(values[i]),"Nonfinite nodal value.");
    }
}

long double weighted(const Domain& d,std::span<const double> values,const Check& check) {
    nodal(d,values,check);
    require(d.weights.size()==d.points.size(),"Missing nodal measures.");
    Sum sum;
    for (Id i=0; i<values.size(); ++i) {
        poll(check,i);
        require(d.weights[i]>0 && std::isfinite(d.weights[i]),"Invalid nodal measure.");
        sum.add(static_cast<long double>(values[i])*d.weights[i]);
    }
    return sum.result();
}

// Return a map in side point order. Coincidence at vertices alone does not
// establish that the volume contains an owner of each selected side.
std::vector<Id> mapSide(const Domain& volume,const Domain& side,const Check& check) {
    validate(volume);
    validate(side);
    require(volume.location==Entity::Region && side.location!=Entity::Region &&
            volume.dimension==side.dimension && volume.thickness==side.thickness &&
            volume.vertices.size()==volume.points.size() && side.vertices.size()==side.points.size() &&
            volume.local.size()==side.local.size(),"Incompatible volume and surface supports.");
    std::vector<Id> result(side.points.size());
    for (Id i=0; i<result.size(); ++i) {
        poll(check,i);
        const Id vertex = side.vertices[i];
        require(vertex<volume.local.size(),"Invalid interface point.");
        const Id v = volume.local[vertex];
        require(v<volume.points.size() && volume.vertices[v]==vertex && volume.points[v]==side.points[i],
                "Interface points must belong to the selected volume.");
        result[i] = v;
    }
    return result;
}

struct Owner {
    Id row=noDomainIndex; // local volume element
    int opposite=-1;      // local corner opposite the facet
};

// The gradient of the omitted shape function points *into* the owner.
// Its negative gives a winding-independent outward direction.
Owner owner(const Domain& volume,const DomainElement& facet,std::span<const Id> map,bool unique) {
    Owner match;
    for (Id cell : facet.owners) {
        if (cell==noDomainIndex) continue;
        require(cell<volume.elementOf.size(),"Incompatible facet owner.");
        const Id row = volume.elementOf[cell];
        if (row==noDomainIndex) continue;
        require(row<volume.elements.size() && volume.elements[row].parent==cell,"Malformed domain owner map.");
        const auto& nodes = volume.elements[row].cell.nodes;
        std::array<bool,4> shared{};
        for (int j=0; j<volume.dimension; ++j) {
            const Id node = facet.cell.nodes[j];
            require(node<map.size(),"Invalid facet point index.");
            const auto end = nodes.begin()+volume.corners;
            const auto it = std::find(nodes.begin(),end,map[node]);
            require(it!=end,"Facet is not attached to its volume owner.");
            shared[static_cast<Id>(it-nodes.begin())]=true;
        }
        const auto missing = std::find(shared.begin(),shared.end(),false);
        require(missing!=shared.end() && std::count(shared.begin(),shared.end(),true)==volume.dimension,
                "Invalid facet connectivity.");
        if (match.row!=noDomainIndex) {
            require(!unique,"Outward flux needs a unique owner on each facet. Restrict the volume first.");
            match.opposite=-1; // continuous field on both sides of an interface
        } else {
            match = {row,static_cast<int>(missing-shared.begin())};
        }
    }
    require(match.row!=noDomainIndex,"The volume has no owner on a selected facet.");
    return match;
}
} // namespace

double integrate(const Domain& d,std::span<const double> values,const Check& check) {
    return finite(weighted(d,values,check));
}

double average(const Domain& d,std::span<const double> values,const Check& check) {
    return finite(weighted(d,values,check)/d.measure);
}

namespace {
struct ProbeStencil {
    std::array<Id,4> nodes;
    std::array<long double,4> shape;
    int corners;

    double evaluate(std::span<const double> samples,Id frames,Id frame) const {
        long double value=0;
        for (int k=0; k<corners; ++k) value += shape[k]*samples[nodes[k]*frames+frame];
        return finite(value);
    }
};

ProbeStencil locateProbe(const Domain& d,const Point& point,const Check& check) {
    for (double x : point) require(std::isfinite(x),"Nonfinite probe coordinate.");
    constexpr long double tolerance = 256*std::numeric_limits<double>::epsilon();
    for (Id row=0; row<d.elements.size(); ++row) {
        poll(check,row);
        const auto& e = d.elements[row];
        const auto& nodes = e.cell.nodes;
        const auto& origin = d.points.at(nodes[0]);
        // Affine P1 coordinates from the dual edge basis. A second check
        // rejects points off the segment or plane of an embedded surface.
        std::array<long double,3> delta{},projection{};
        std::array<long double,4> shape{1,0,0,0};
        for (int j=0; j<3; ++j) delta[j] = static_cast<long double>(point[j])-origin[j];
        long double h=0;
        bool inside=true;
        for (int k=1; k<d.corners && inside; ++k) {
            const auto& corner = d.points.at(nodes[k]);
            for (int j=0; j<3; ++j) shape[k] += e.gradients[k][j]*delta[j];
            if (!(shape[k]>=-tolerance && shape[k]<=1+tolerance)) {
                inside=false;
                break;
            }
            shape[0] -= shape[k];
            for (int j=0; j<3; ++j) {
                const auto edge = static_cast<long double>(corner[j])-origin[j];
                h = std::max(h,std::abs(edge));
                projection[j] += shape[k]*edge;
            }
        }
        if (!inside || !(shape[0]>=-tolerance && shape[0]<=1+tolerance)) continue;
        for (int j=0; j<3; ++j)
            if (std::abs(delta[j]-projection[j])>tolerance*h) inside=false;
        if (!inside) continue;
        return {nodes,shape,d.corners};
    }
    throw std::invalid_argument("Probe is outside the selected domain.");
}
} // namespace

double probe(const Domain& d,std::span<const double> values,const Point& point,const Check& check) {
    nodal(d,values,check);
    return locateProbe(d,point,check).evaluate(values,1,0);
}

std::vector<double> probeHistory(const Domain& d,std::span<const double> samples,Id frames,
                                 const Point& point,const Check& check) {
    validate(d);
    require(frames>0 && samples.size()%frames==0 && samples.size()/frames==d.points.size(),
            "Expected one sample per domain point per frame.");
    const auto stencil=locateProbe(d,point,check);
    for (Id i=0; i<samples.size(); ++i) {
        poll(check,i);
        require(std::isfinite(samples[i]),"Nonfinite nodal value.");
    }
    std::vector<double> result(frames);
    for (Id frame=0; frame<frames; ++frame) {
        poll(check,frame);
        result[frame]=stencil.evaluate(samples,frames,frame);
    }
    return result;
}

std::vector<double> trace(const Domain& volume,const Domain& side,std::span<const double> values,const Check& check) {
    nodal(volume,values,check);
    const auto map = mapSide(volume,side,check);
    for (Id i=0; i<side.elements.size(); ++i) {
        poll(check,i);
        owner(volume,side.elements[i],map,false);
    }
    std::vector<double> result(map.size());
    for (Id i=0; i<map.size(); ++i) {
        poll(check,i);
        result[i]=values[map[i]];
    }
    return result;
}

std::vector<double> jump(const Domain& a,const Domain& b,const Domain& side,
                         std::span<const double> av,std::span<const double> bv,const Check& check) {
    nodal(a,av,check);
    nodal(b,bv,check);
    require(side.location==Entity::Interface,"Jump requires an internal interface.");
    const auto ai = mapSide(a,side,check);
    const auto bi = mapSide(b,side,check);
    for (Id i=0; i<side.elements.size(); ++i) {
        poll(check,i);
        const auto first = owner(a,side.elements[i],ai,false);
        const auto second = owner(b,side.elements[i],bi,false);
        require(first.opposite<0 || second.opposite<0 ||
                a.elements[first.row].parent!=b.elements[second.row].parent,
                "Both jump fields are restricted to the same side of the interface.");
    }
    std::vector<double> result(ai.size());
    for (Id i=0; i<ai.size(); ++i) {
        poll(check,i);
        result[i] = finite(static_cast<long double>(av[ai[i]])-bv[bi[i]]);
    }
    return result;
}

double outwardFlux(const Domain& volume,const Domain& side,std::span<const Point> flux,const Check& check) {
    require(flux.size()==volume.elements.size(),"Expected one physical flux vector per volume element.");
    const auto map = mapSide(volume,side,check);
    Sum sum;
    for (Id i=0; i<side.elements.size(); ++i) {
        poll(check,i);
        const auto& facet=side.elements[i];
        const auto parent = owner(volume,facet,map,true);
        const auto& grad = volume.elements[parent.row].gradients[parent.opposite];
        const double length = std::hypot(grad[0],grad[1],grad[2]);
        require(std::isfinite(length) && length>0 && facet.measure>0 && std::isfinite(facet.measure),
                "Invalid geometry for normal flux.");
        long double projection=0;
        for (int j=0; j<volume.dimension; ++j) {
            const double x = flux[parent.row][j];
            require(std::isfinite(x),"Nonfinite flux value.");
            projection -= static_cast<long double>(grad[j])/length*x;
        }
        sum.add(projection*facet.measure);
    }
    return finite(sum.result());
}

} // namespace penta::mp
