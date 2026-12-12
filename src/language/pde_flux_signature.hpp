#pragma once
#include "frontend.hpp"
#include <algorithm>

namespace penta::language {
struct PdeFluxSignature {
    std::vector<OdeVariable> fields;
    std::size_t width = 0;
    std::string error;
};

inline PdeFluxSignature pdeFluxSignature(const FunctionDefinition& function, bool planar = false) {
    PdeFluxSignature signature;
    if (!function.native || function.extension) {
        signature.error = "pdeflux requires a declared native Studio function.";
        return signature;
    }
    const auto returns = function.result == Type::Tuple ? function.results : std::vector<Type>{function.result};
    const std::size_t leading = planar ? 5 : 3;
    if (returns.empty() || returns.size() > 64 || function.parameters.size() < leading + returns.size() ||
        !std::all_of(function.parameters.begin(), function.parameters.begin() + leading,
            [](const auto& parameter) { return parameter.type == Type::Real; })) {
        signature.error = planar
            ? "A planar flux leads with real time, face x and y, then two real components of the unit normal, followed by one state per result."
            : "A flux leads with real time, face position, unit normal, then one state per result.";
        return signature;
    }
    for (std::size_t index = 0; index < returns.size(); ++index) {
        const auto parameterIndex = index + leading;
        auto field = function.parameters[parameterIndex];
        if (parameterIndex < function.parameterSchemas.size()) field.schema = function.parameterSchemas[parameterIndex];
        if (field.type != Type::Real && field.type != Type::Pentarnion && field.type != Type::Element) {
            signature.error = "Conserved fields must be real scalars, Pentarnions or elements of a declared algebra.";
            return signature;
        }
        const auto width = coordinateWidth(field.type, field.schema);
        if (!width || width > 64 - signature.width || returns[index] != field.type) {
            signature.error = "Flux results must match the conserved field types in order, with at most 64 coefficients in total.";
            return signature;
        }
        if (field.type == Type::Element) {
            const auto schema = function.result == Type::Tuple && function.resultSchema && index < function.resultSchema->elements.size()
                ? function.resultSchema->elements[index].schema : function.resultSchema;
            if (!schema || !schema->algebra || schema->algebra->hash() != field.schema->algebra->hash()) {
                signature.error = "Each flux result must preserve its conserved field's immutable algebra definition.";
                return signature;
            }
        }
        signature.width += width;
        signature.fields.push_back(std::move(field));
    }
    return signature;
}
}
