#include "penta/thermomechanics.hpp"
#include <algorithm>
#include <cmath>
#include <utility>
#include <stdexcept>

namespace penta::mp {
double freeExpansion(double alpha,double deltaT,double beta,double deltaC) {
    const double extension=alpha*deltaT+beta*deltaC;
    if (!std::isfinite(extension)) throw std::invalid_argument("Nonfinite thermal or chemical expansion.");
    return extension;
}

double ExpansionField::extension(std::size_t cell,const Bary& b) const {
    const auto& e=space.elements.at(space.domain.elementOf.at(cell));
    const auto basis=evaluateSpace(e,b);
    double value=0;
    for(int i=0;i<e.count;++i) value+=values.at(e.nodes[i])*basis.values[i];
    const double result=coefficient.at(cell)*(value-reference);
    if(!std::isfinite(result)) throw std::invalid_argument("Invalid free strain.");
    return result;
}

EmitExpansionEntry expansionBlock(const ExpansionField& field,EmitSolidEntry emit) {
    if(!emit || field.values.size()!=field.space.points.size() ||
       field.coefficient.size()!=field.space.domain.elementOf.size())
        throw std::invalid_argument("Invalid coupled expansion block.");
    return [&field,emit=std::move(emit)](std::size_t row,std::size_t cell,
                                         const Bary& b,const Point& x,double weight) {
        const auto& e=field.space.elements.at(field.space.domain.elementOf.at(cell));
        const auto basis=evaluateSpace(e,b);
        const double factor=weight*field.coefficient.at(cell);
        if(!std::isfinite(factor)) throw std::invalid_argument("Invalid expansion derivative.");
        for(int j=0;j<field.space.domain.dimension;++j) {
            const double scale=std::max({1.,std::abs(basis.point[j]),std::abs(x[j])});
            if(std::abs(basis.point[j]-x[j])>1e-12*scale)
                throw std::invalid_argument("Expansion field must use the same reference mesh.");
        }
        for(int k=0;k<e.count;++k) {
            const double value=factor*basis.values[k];
            if(value!=0) emit(row,e.nodes[k],value);
        }
    };
}
} // namespace penta::mp
