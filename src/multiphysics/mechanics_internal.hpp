#pragma once
#include "penta/mechanics.hpp"
#include <Eigen/SparseCore>
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace penta::mp::solid_detail {
using Id=std::size_t;
using Vector=Eigen::VectorXd;
using Matrix=Eigen::SparseMatrix<double>;
using Entry=Eigen::Triplet<double>;
inline void need(bool b,const std::string& message) {
    if (!b) throw std::invalid_argument(message);
}
inline void poll(const Check& check,Id i=0) {
    if (check && i%32==0) check();
}
inline double dot(const Point& a,const Point& b) {
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}
inline Point cross(const Point& a,const Point& b) {
    return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
}
inline void add(Point& out,double scale,const Point& v) {
    for (int k=0;k<3;++k) out[k]+=scale*v[k];
}
inline void vectorInput(const Point& v,int d) {
    for (int k=0;k<3;++k) need(std::isfinite(v[k]) && (k<d || !v[k]),
        "Expected a finite vector matching the solid dimension.");
}
inline const Selection& selection(const Component& c,const std::string& name) {
    const Selection* found=nullptr;
    for (auto& s:c.selections) if (s.name==name) {
        need(!found,"Ambiguous solid selection "+name+".");
        found=&s;
    }
    need(found && !name.empty(),"Unknown solid selection "+name+".");
    return *found;
}

// Constrain in physical axes first, then solve only for the orthogonal
// complement. This also handles non-axis-aligned planar rollers.
struct Frame {
    Point prescribed{};
    std::array<Point,3> fixed{}, free{};
    int nfixed=0, nfree=0;
    Id start=0;
};
struct Support {
    std::vector<Frame> frames;
    std::vector<Point> loads;
    std::vector<Id> component;
    Id count=0, dofs=0;
};
Support supports(const Component&,const SolidStudy&,const Space&,const Check&,bool requireAnchors=true);

// Determine and remove only genuine constant-pressure null modes in
// incompressible connected components. Leave the original residual intact.
std::vector<Id> pressureGauges(const Support&,const Matrix&);
void applyGauges(Matrix&,Vector&,const Vector&,const std::vector<Id>&);
void centrePressure(Vector&,const Support&,const std::vector<Id>&,const Space&);
Vector solveBlock(Matrix&,const Vector&,const Vector&,const SolidStudy&,Id&,const Check&);
} // namespace penta::mp::solid_detail
