#include "penta/surface.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id = std::size_t;
using Face = std::array<Id,3>;
using Vector = std::array<long double,3>;

void poll(const Check& check, Id i) {
    if (check && i % 1024 == 0) check();
}

long double dot(const Vector& a, const Vector& b) {
    return a[0]*b[0] + a[1]*b[1] + a[2]*b[2];
}

Vector cross(const Vector& a, const Vector& b) {
    return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
}

double finite(long double x) {
    const auto result = static_cast<double>(x);
    if (!std::isfinite(result)) throw std::invalid_argument("Unrepresentable surface geometry or stiffness.");
    return result;
}

void geometry(SurfaceElement& e, const SurfaceMesh& surface, Id d, double thickness) {
    const auto& nodes = e.facet.nodes;
    const auto& origin = surface.points[nodes[0]];
    std::array<Vector,2> edges{};
    long double h = 0;
    for (Id j=1; j<d; ++j) {
        const auto& p = surface.points[nodes[j]];
        for (Id k=0; k<3; ++k) {
            const auto delta = static_cast<long double>(p[k])-origin[k];
            edges[j-1][k] = delta;
            h = std::max(h,std::abs(delta));
        }
    }
    if (!(h > 0 && std::isfinite(h))) throw std::invalid_argument("Invalid surface edge length.");
    for (auto& edge : edges) for (auto& x : edge) x /= h;

    // Work on a normalized simplex. Its dual edge vectors are the tangential
    // P1 gradients. Scaling the stiffness separately avoids squaring 1/h.
    const auto& [a,b] = edges;
    std::array<Vector,3> g{};
    long double stiffnessScale;
    if (d == 2) {
        const auto square = dot(a,a);
        const auto length = std::sqrt(square);
        for (Id k=0; k<3; ++k) g[1][k] = a[k]/square;
        e.measure = finite(h*thickness*length);
        stiffnessScale = thickness*length/h;
    } else {
        const auto normal = cross(a,b);
        const auto square = dot(normal,normal);
        if (!(square > 0)) throw std::invalid_argument("Degenerate surface triangle.");
        g[1] = cross(b,normal);
        g[2] = cross(normal,a);
        for (Id k=0; k<3; ++k) {
            g[1][k] /= square;
            g[2][k] /= square;
        }
        stiffnessScale = std::sqrt(square)/2;
        e.measure = finite(stiffnessScale*h*h);
    }
    for (Id k=0; k<3; ++k) g[0][k] = -g[1][k]-g[2][k];
    for (Id i=0; i<d; ++i) {
        for (Id k=0; k<3; ++k) e.gradients[i][k] = finite(g[i][k]/h);
        for (Id j=0; j<=i; ++j) {
            const double stiffness = finite(stiffnessScale*dot(g[i],g[j]));
            if (i == j && stiffness <= 0) throw std::invalid_argument("Surface stiffness underflow.");
            e.stiffness[3*i+j] = e.stiffness[3*j+i] = stiffness;
        }
    }
}

// Compare unordered physical vertices for ownership, retaining the incoming
// facet order for all output arrays. The third edge slot is padding in 2D.
Face key(Face nodes, Id d) {
    if (d == 2) nodes[2] = 0;
    std::sort(nodes.begin(),nodes.end());
    return nodes;
}
} // namespace

SurfaceMesh buildSurface(const Mesh& mesh, std::span<const Id> facets,
                         double thickness, const Check& check) {
    if (facets.empty() || facets.size() > mesh.boundary.size())
        throw std::invalid_argument("Specify a nonempty selection of distinct exterior facets.");
    if (!std::isfinite(thickness) || thickness <= 0 || (mesh.dimension == 3 && thickness != 1))
        throw std::invalid_argument("Positive thickness applies only to planar surfaces.");

    // Reuse the volume compiler's topology checks, including unique exterior
    // ownership and opposite orientations across interior faces.
    select(mesh,{"surface",Entity::Boundary,{},{}},check);
    const Id d = static_cast<Id>(mesh.dimension);
    SurfaceMesh surface;
    surface.elements.reserve(facets.size());
    std::vector<Id> local(mesh.vertices.size(),mesh.vertices.size());
    std::map<Face,Id> pending;
    long double total = 0;
    for (Id i=0; i<facets.size(); ++i) {
        poll(check,i);
        if (facets[i] >= mesh.boundary.size()) throw std::invalid_argument("Surface facet index out of range.");
        const auto& f = mesh.boundary[facets[i]];
        if (!pending.emplace(key(f.nodes,d),i).second) throw std::invalid_argument("Repeated surface facet.");
        auto& e = surface.elements.emplace_back();
        e.facet.tag = f.tag;
        for (Id j=0; j<d; ++j) {
            const Id vertex = f.nodes[j];
            if (local[vertex] == mesh.vertices.size()) {
                local[vertex] = surface.points.size();
                surface.vertices.push_back(vertex);
                surface.points.push_back(mesh.vertices[vertex]);
                surface.weights.push_back(0);
            }
            e.facet.nodes[j] = local[vertex];
        }
        geometry(e,surface,d,thickness);
        const double weight = e.measure/static_cast<double>(d);
        if (!(weight > 0)) throw std::invalid_argument("Surface nodal weight underflow.");
        for (Id j=0; j<d; ++j) surface.weights[e.facet.nodes[j]] += weight;
        total += e.measure;
    }
    surface.measure = finite(total);

    // A contact can assign different solution indices to the same physical
    // vertex. Coupling must go through the owner and its local cell corners.
    for (Id cell=0; cell<mesh.cells.size() && !pending.empty(); ++cell) {
        poll(check,cell);
        const auto& vertices = mesh.cells[cell].nodes;
        for (Id omit=0; omit<=d; ++omit) {
            Face face{};
            Id slot = 0;
            for (Id j=0; j<=d; ++j) if (j != omit) face[slot++] = vertices[j];
            const auto it = pending.find(key(face,d));
            if (it == pending.end()) continue;
            auto& e = surface.elements[it->second];
            e.owner = cell;
            for (Id j=0; j<d; ++j) {
                const auto node = surface.vertices[e.facet.nodes[j]];
                const auto corner = std::find(vertices.begin(),vertices.begin()+d+1,node);
                e.corners[j] = static_cast<Id>(corner-vertices.begin());
            }
            pending.erase(it);
        }
    }
    if (!pending.empty()) throw std::invalid_argument("Surface facet has no owning cell.");
    return surface;
}
} // namespace penta::mp
