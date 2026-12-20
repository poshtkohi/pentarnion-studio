#pragma once
#include "nonlinear.hpp"
#include "spaces.hpp"

namespace penta::mp {
struct ErrorReport {
    double l2=0,maximum=0,referenceNorm=0,measure=0;
    std::vector<double> nodalError;
    std::string json;
};
using ExactField=std::function<double(Point,double)>;
// P1 simplex connectivity and physical measures. maximum is a nodal norm.
ErrorReport verifyField(const Domain&,std::span<const double>,const ExactField&,
                        double time=0,const Check& check={});
double convergenceOrder(std::span<const double> sizes,std::span<const double> errors);
double checkTangent(const ResidualFunction&,const LinearAction&,std::span<const double>,
                    const Check& check={});
}
