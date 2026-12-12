#pragma once

#include <cstddef>
#include <functional>
#include <span>
#include <vector>

namespace penta::inference {

enum class PassageDirection { Above, Below };

struct ThresholdPassageRequest {
    std::span<const double> time;
    std::span<const double> paths; // Row-major, time rows and one column per path.
    std::size_t pathCount=0;
    double level=0;
    PassageDirection direction=PassageDirection::Above;
    double confidence=0.95;
    std::size_t maximumSamples=8'000'000;
    std::function<void()> poll;
};

struct ThresholdPassageResult {
    std::vector<double> eventOrCensorTime;
    std::vector<std::size_t> firstHitIndex; // One-based; 0 means right-censored.
    std::size_t events=0;
    double probability=0,lower=0,upper=0;
};

ThresholdPassageResult sampledThresholdPassage(const ThresholdPassageRequest& request);

} // namespace penta::inference
