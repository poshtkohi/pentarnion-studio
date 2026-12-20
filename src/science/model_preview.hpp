#pragma once
#include <penta/preview.hpp>
#include <filesystem>
#include <memory>

namespace penta::cad {
// One instance per document. Access only on the host's serial CAD worker.
// Completed geometry can be reused across numeric edits and material changes.
class ModelPreview {
    struct Entry;
    std::vector<std::shared_ptr<const Entry>> cache;
public:
    mp::preview::Display build(const mp::builder::Model&,const std::filesystem::path& base,
                               std::size_t through,const mp::scene::Check&);
};
}
