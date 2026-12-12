#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <stdexcept>
#include <vector>

namespace penta::inference::bayes {

enum class ErrorKind { Input, Resource, Cancelled, Arithmetic };

class Error final : public std::runtime_error {
public:
    Error(ErrorKind kind,const char* message) : std::runtime_error(message), kind(kind) {}
    ErrorKind kind;
};

struct Request {
    std::span<const double> prior,logLikelihood,impossible,candidates;
    std::size_t candidateColumns=0;
    std::uint64_t maximumWork=100'000'000;
    std::function<bool()> cancelled;
    std::function<void(std::size_t)> charge;
};

struct Result {
    std::vector<double> prior,posterior,mean,covariance;
    std::size_t mapIndex=0,eligible=0,roundedZero=0;
    std::uint64_t work=0;
    double logEvidence=0,entropy=0,effectiveCount=0,normalizationError=0;
};

Result update(const Request& request);

struct DesignRequest {
    std::span<const double> prior, likelihoods;
    std::size_t designs=0,outcomes=0;
    std::uint64_t maximumWork=100'000'000;
    std::function<bool()> cancelled;
    std::function<void(std::size_t)> charge;
};

struct DesignResult {
    std::vector<double> information,expectedEntropy,predictive;
    double priorEntropy=0;
    std::size_t bestIndex=0;
    std::uint64_t work=0;
};

DesignResult design(const DesignRequest& request);

struct AdaptiveDesignRequest {
    DesignRequest design;
    std::size_t horizon=2,maximumPolicyNodes=4096;
    bool repeat=false;
};

struct AdaptiveDesignResult {
    std::vector<double> rootInformation,policy;
    double priorEntropy=0,information=0,expectedEntropy=0;
    std::size_t bestIndex=0,nodeCount=0;
    std::uint64_t work=0;
};

AdaptiveDesignResult adaptiveDesign(const AdaptiveDesignRequest& request);

} // namespace penta::inference::bayes

