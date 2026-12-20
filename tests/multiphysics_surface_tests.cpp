#include "penta/surface.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace {
using namespace penta::mp;
using Id = std::size_t;
using Rows = std::vector<Id>;
int checks = 0;

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
    ++checks;
}

void near(double actual, double expected) {
    check(std::abs(actual-expected) <= 1e-12*(1+std::abs(expected)),"Unexpected surface result.");
}

void rejects(const auto& run) {
    try { run(); }
    catch (const std::invalid_argument&) { ++checks; return; }
    throw std::runtime_error("Invalid surface accepted.");
}

Mesh planar() {
    // Two triangles on opposite sides of an interface. The trailing 2D
    // entries carry arbitrary padding, including invalid vertex IDs.
    return {2,{{0,0},{3,4},{-4,3},{-1,7}},
            {{{2,1,0,77},1},{{1,2,3,88},2}},
            {{{1,0,99},4},{{3,1,88},9},{{2,3},10}},{{{1,2},11}}};
}

Mesh volume(double scale=1) {
    return {3,{{0,0,0},{scale,0,0},{0,scale,0},{0,0,scale}},
            {{{3,0,2,1},1}},{{{1,3,2},5},{{0,1,2},6}},{}};
}

void verify(const Mesh& mesh, const Rows& rows, const SurfaceMesh& s) {
    const auto d = static_cast<Id>(mesh.dimension);
    check(s.elements.size() == rows.size(),"Selection size changed.");
    check(s.vertices.size() == s.points.size() && s.points.size() == s.weights.size(),"Surface point tables.");
    near(std::accumulate(s.weights.begin(),s.weights.end(),0.),s.measure);
    std::vector<double> weights(s.points.size());
    double energy = 0, net = 0;
    for (Id row=0; row<rows.size(); ++row) {
        const auto& e = s.elements[row];
        const auto& f = mesh.boundary[rows[row]];
        check(e.facet.tag == f.tag,"Facet tag changed.");
        for (Id i=0; i<d; ++i) {
            const auto p = e.facet.nodes[i];
            check(s.vertices.at(p) == f.nodes[i],"Wrong parent vertex or facet ordering.");
            check(mesh.cells.at(e.owner).nodes.at(e.corners[i]) == f.nodes[i],"Wrong trace corner.");
            check(s.points[p] == mesh.vertices.at(f.nodes[i]),"Wrong surface point.");
            weights[p] += e.measure/static_cast<double>(d);
            double sum = 0, residual = 0;
            for (Id j=0; j<d; ++j) {
                const auto q = e.facet.nodes[j];
                const double k = e.stiffness[3*i+j];
                near(k,e.stiffness[3*j+i]);
                sum += k;
                residual += k*(1+static_cast<double>(q));
                // Each basis is affine on the facet and interpolates the
                // Kronecker data between corner zero and corner j.
                double change = 0;
                for (Id axis=0; axis<3; ++axis)
                    change += e.gradients[i][axis]*(s.points[q][axis]-s.points[e.facet.nodes[0]][axis]);
                near(change,(i==j)-(i==0));
            }
            near(sum,0);
            net += residual;
            energy += residual*(1+static_cast<double>(p));
        }
    }
    near(net,0);
    check(energy > 0,"Diffusion energy must be positive for nonconstant data.");
    for (Id i=0; i<weights.size(); ++i) near(s.weights[i],weights[i]);
}

void edges() {
    const auto mesh = planar();
    const Rows rows{1,0};
    auto s = buildSurface(mesh,rows,.4);
    verify(mesh,rows,s);
    check(s.vertices == Rows{3,1,0},"Expected compact first-encounter numbering.");
    near(s.measure,4);
    near(s.weights[0],1);
    near(s.weights[1],2);
    near(s.weights[2],1);
    const auto& first = s.elements[0];
    const auto& second = s.elements[1];
    check(first.owner==1 && first.corners[0]==2 && first.corners[1]==0,"First edge owner.");
    check(second.owner==0 && second.corners[0]==1 && second.corners[1]==2,"Second edge owner.");
    // Simulate a split trace at vertex 1. Adjacent surface elements must
    // select different bulk unknowns at the same physical point.
    auto traced = mesh.cells;
    traced[1].nodes[0] = 4;
    check(traced[first.owner].nodes[first.corners[1]] == 4 &&
          traced[second.owner].nodes[second.corners[0]] == 1,"Lost bulk trace distinction.");
    near(first.gradients[1][0],.16);
    near(first.gradients[1][1],-.12);
    near(second.gradients[0][0],.12);
    near(second.gradients[0][1],.16);
    for (const auto& e : s.elements) {
        near(e.measure,2);
        near(e.stiffness[0],.08);
        near(e.stiffness[1],-.08);
        near(e.stiffness[4],.08);
        near(e.stiffness[8],0);
    }
}

void triangles() {
    auto mesh = volume();
    const Rows rows{0,1};
    const auto s = buildSurface(mesh,rows);
    verify(mesh,rows,s);
    const double area = std::sqrt(3.)/2;
    near(s.measure,area+.5);
    const auto& face = s.elements[0];
    near(face.measure,area);
    for (Id i=0; i<3; ++i) {
        // Orthogonally project each coordinate gradient onto x+y+z=1.
        const Id axis = mesh.boundary[0].nodes[i]-1;
        for (Id j=0; j<3; ++j) {
            near(face.gradients[i][j],(j==axis)-1./3);
            near(face.stiffness[3*i+j],area*((i==j)-1./3));
        }
    }
    near(s.elements[1].stiffness[0],1);
    near(s.elements[1].stiffness[4],.5);
    near(s.elements[1].stiffness[5],0);

    // Reversing both the volume and facet order preserves the physical operator.
    std::swap(mesh.cells[0].nodes[0],mesh.cells[0].nodes[2]);
    std::swap(mesh.boundary[0].nodes[0],mesh.boundary[0].nodes[2]);
    const auto reversed = buildSurface(mesh,rows);
    verify(mesh,rows,reversed);
    for (Id i=0; i<3; ++i) for (Id j=0; j<3; ++j)
        near(reversed.elements[0].gradients[i][j],face.gradients[2-i][j]);

    // Under uniform scaling by h, area scales by h^2, gradients by h^-1,
    // and the triangle stiffness remains unchanged.
    for (double h : {1e-80,1e80}) {
        const auto scaled = buildSurface(volume(h),Rows{0});
        const auto& other = scaled.elements[0];
        near(scaled.measure/(h*h),area);
        near(other.gradients[0][0]*h,face.gradients[0][0]);
        near(other.stiffness[0],face.stiffness[0]);
    }
}

void errors() {
    rejects([]{buildSurface(planar(),{});});
    rejects([]{buildSurface(planar(),Rows{3});});
    rejects([]{buildSurface(planar(),Rows{0,0});});
    rejects([]{buildSurface(planar(),Rows{0},0);});
    rejects([]{buildSurface(planar(),Rows{0},std::numeric_limits<double>::infinity());});
    rejects([]{buildSurface(planar(),Rows{0},std::numeric_limits<double>::max());});
    rejects([]{buildSurface(volume(),Rows{0},.5);});
    rejects([]{buildSurface(volume(1e-200),Rows{0});});
    rejects([]{buildSurface(volume(1e200),Rows{0});});
    auto mesh = planar();
    mesh.boundary[0].nodes = {1,2};
    rejects([&]{buildSurface(mesh,Rows{0});});
    mesh = volume();
    mesh.boundary[0].nodes[1] = 8;
    rejects([&]{buildSurface(mesh,Rows{0});});
    mesh = volume();
    mesh.vertices[2] = {2,0,0};
    rejects([&]{buildSurface(mesh,Rows{0});});
    mesh = volume();
    mesh.vertices[2][1] = std::numeric_limits<double>::quiet_NaN();
    rejects([&]{buildSurface(mesh,Rows{0});});
    struct Cancelled {};
    try { buildSurface(planar(),Rows{1},1,[]{throw Cancelled{};}); }
    catch (const Cancelled&) { ++checks; return; }
    throw std::runtime_error("Cancellation ignored.");
}
} // namespace

int main() {
    try {
        edges();
        triangles();
        errors();
        std::cout << checks << " surface checks passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
