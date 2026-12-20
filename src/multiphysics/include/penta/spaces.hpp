#pragma once
#include "geometry.hpp"
#include "quadrature.hpp"
#include <map>

namespace penta::mp {
struct SpaceElement {
    Geometry geometry;
    int order=1, count=0;
    std::array<std::size_t,10> nodes{};
    std::array<int,6> edgeSlots{-1,-1,-1,-1,-1,-1};
    double measure=0;
};
struct Space {
    Domain domain;
    int order=1;
    std::vector<Point> points;
    std::map<EdgeKey,std::size_t> edges; // sorted global vertex IDs -> local DOF
    std::vector<SpaceElement> elements;
    std::vector<double> weights; // integrated shape functions, not lumped masses
    double measure=0;
};
struct BasisPoint : Basis {
    Point point{},normal{};
    double measure=0;
};
// Domain coordinates already in SI. Component supplies geometry in mesh units.
// Orders in local domain element order. Shared P1/P2 edges have a linear trace.
Space buildSpace(const Component&,const Domain&,int order,const Check& check={});
Space buildSpace(const Component&,const Domain&,std::span<const int> orders,const Check& check={});
BasisPoint evaluateSpace(const SpaceElement&,const Bary&);
std::pair<std::size_t,Bary> locate(const Space&,const Point&,const Check& check={});
double probe(const Space&,std::span<const double>,const Point&,const Check& check={});
double integrate(const Space&,std::span<const double>,const Check& check={});
double average(const Space&,std::span<const double>,const Check& check={});
} // namespace penta::mp
