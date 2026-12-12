#pragma once

#include "ordered_identity.hpp"
#include <stdexcept>

namespace penta::lean {
struct Template {
    std::string claimId, statement, polarity, source;
};
struct InvalidEvidence : std::runtime_error { using std::runtime_error::runtime_error; };
struct Unsupported : std::runtime_error { using std::runtime_error::runtime_error; };
std::filesystem::path bundlePath(const std::filesystem::path& executableDirectory);
Template render(const ordered::Json& evidence);
ordered::Json info(const std::filesystem::path& bundle,const std::shared_ptr<std::atomic_bool>& cancelled={});
ordered::Json check(const ordered::Json& evidence,const std::filesystem::path& bundle,double timeout,
                    const std::shared_ptr<std::atomic_bool>& cancelled={});
}

