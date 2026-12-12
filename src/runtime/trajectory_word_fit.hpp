#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace penta::research {

struct WordFitMatrix {
    std::span<const double> entries;
    std::size_t rows = 0;
    std::size_t columns = 0;
};

struct WordFitOptions {
    std::size_t window = 1;
    double rankTolerance = 1e-12;
    double fitTolerance = 1e-6;
    double groupThreshold = 0;
    std::vector<std::uint32_t> groups;
    std::optional<std::size_t> structuralRank;
};

struct WordFitResult {
    std::string status;
    std::vector<double> coefficients, normalizedSingularValues, columnScales;
    std::vector<double> activeColumns;
    std::size_t trainingWindows = 0, heldoutWindows = 0;
    std::size_t trainingTrajectories = 0, heldoutTrajectories = 0;
    std::size_t rank = 0, selectedRank = 0;
    double trainingRms = 0, trainingRelativeResidual = 0, heldoutRms = 0, heldoutRelativeResidual = 0;
    double normalizedReciprocalCondition = 0;
    bool trainingCompatible = false, heldoutCompatible = false;
    bool structuralRankConflict = false;
};

WordFitResult fitWordTrajectories(WordFitMatrix samples, WordFitMatrix dictionary, WordFitMatrix offset,
                                  const WordFitOptions& options,
                                  const std::function<void(std::size_t)>& account = {});

}

