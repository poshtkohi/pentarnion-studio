#pragma once

#include "frontend.hpp"
#include <string_view>

namespace penta::language {

[[nodiscard]] inline Type precisionContractionType(Type a,Type b) noexcept {
    if(!precisionScalarType(a)||!precisionScalarType(b))return Type::Invalid;
    if(a==Type::MpComplex||b==Type::MpComplex)return Type::MpComplex;
    if(a==Type::MpReal||b==Type::MpReal)
        return complexPrecisionType(a)||complexPrecisionType(b)?Type::MpComplex:Type::MpReal;
    if(a==Type::GaussianRational||b==Type::GaussianRational)return Type::GaussianRational;
    if(a==Type::Rational||b==Type::Rational)return Type::Rational;
    return Type::BigInteger;
}

[[nodiscard]] inline Type precisionTensorArithmeticType(Type a,Type b,std::string_view operation) noexcept {
    if(a==Type::Integer)a=Type::BigInteger;
    if(b==Type::Integer)b=Type::BigInteger;
    const auto type=precisionContractionType(a,b);
    return type==Type::BigInteger&&(operation=="/"||operation=="./")?Type::Rational:type;
}

[[nodiscard]] inline Type precisionReductionType(Type entry,std::string_view operation) noexcept {
    if(!precisionScalarType(entry))return Type::Invalid;
    if(operation=="variance"||operation=="sample_variance")
        return pointScalarType(entry)?Type::MpReal:Type::Rational;
    if(operation=="sum")return entry;
    if(operation=="mean")return entry==Type::BigInteger?Type::Rational:entry;
    if(!complexPrecisionType(entry)) {
        if(operation=="min"||operation=="max"||operation=="range")return entry;
        if(operation=="median")
            return entry==Type::BigInteger?Type::Rational:entry;
    }
    return Type::Invalid;
}

} // namespace penta::language