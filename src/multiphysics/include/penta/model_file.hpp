#pragma once

#include "penta/builder.hpp"
#include "penta/scene.hpp"

namespace penta::mp::builder {
// A document stores source and optional display snapshots. External CAD
// files remain references. No execution state or machine paths are added.
struct ModelFile {
    Model model;
    std::string algebraId="A_gamma_v1", languageVersion="0.2";
    double gamma=1.;
    std::optional<scene::Mesh> mesh, resultMesh;
    std::vector<scene::Field> fields;
};

inline constexpr std::size_t maxFileBytes=256u*1024*1024;

// PMP v1. Reject malformed data with std::invalid_argument. Neither
// operation evaluates source, opens referenced files or starts a solver.
std::string encode(const ModelFile&);
ModelFile decode(std::string_view bytes);
} // namespace penta::mp::builder
