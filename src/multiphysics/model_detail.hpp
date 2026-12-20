#pragma once
#include "penta/mp.hpp"
namespace penta::mp::detail {
// Share SI geometry, material coverage, selection, field and boundary checks
// with the linear compiler. A non-null material map defers volume laws.
Problem compileBase(const Model&,const Study&,std::size_t,const Check&,std::vector<std::size_t>*);
Tensor readTensor(const Quantity&,std::string_view,int);
struct Units { std::string field, conductivity, source, flux, transfer; };
Units units(const Field&);
} // namespace penta::mp::detail
