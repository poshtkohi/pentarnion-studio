#pragma once

#include <nlohmann/json.hpp>
#include <atomic>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace penta::ordered {
using Json = nlohmann::json;
struct Node {
    unsigned variable = 0;
    unsigned left = 0;
    unsigned right = 0;
};
struct Term {
    std::string coefficient;
    unsigned root;
};
struct Claim {
    std::string algebra;
    std::vector<std::string> variables;
    std::vector<Node> nodes;
    std::vector<Term> terms;
    unsigned degree = 0;
    unsigned dimension() const { return algebra == "quaternion" ? 4 : 5; }
};
struct VerifyOptions {
    std::filesystem::path modules;
    std::shared_ptr<std::atomic_bool> cancelled;
    std::function<void(std::size_t)> charge;
    std::size_t tupleLimit = 125;
    bool expandRepeated = false;
    std::vector<unsigned> witness;
};
struct Sample {
    std::string group;
    Claim claim;
};
struct Packed {
    std::vector<double> kind, left, right, token, offsets, roots, coefficients, termOffsets, labels;
};
Claim fromWords(std::string_view algebra, unsigned variables,
                const std::vector<std::pair<std::string,std::string>>& terms);
Claim readClaim(const Json& document);
Json envelope(const Claim& claim);
Json verify(const Claim& claim, const VerifyOptions& options = {});
bool multilinear(const Claim& claim);
std::string wordText(const Claim& claim);
std::string normalizedGroup(const Claim& claim);
Claim fixture(std::string_view algebra, std::string_view name);
std::vector<Sample> corpus(std::string_view algebra, bool heldOut);
Packed pack(const std::vector<Sample>& samples, const VerifyOptions& options, bool labels);
Json compare(std::string_view algebra, const std::vector<double>& scores,
             std::size_t budget, const VerifyOptions& options);
}

