#include "trajectory_word_fit.hpp"

#include <Eigen/SVD>

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <numeric>
#include <set>
#include <stdexcept>

namespace penta::research {
namespace {

using Matrix = Eigen::MatrixXd;
using Vector = Eigen::VectorXd;
using Index = Eigen::Index;
using Account = std::function<void(std::size_t)>;

constexpr std::size_t maxSamples = 10000;
constexpr std::size_t maxStates = 16;
constexpr std::size_t maxWords = 32;
constexpr std::size_t maxEntries = 400000;

void checkMatrix(WordFitMatrix matrix) {
    if (matrix.columns > maxEntries || (matrix.columns && matrix.rows > maxEntries / matrix.columns) ||
        matrix.entries.size() != matrix.rows * matrix.columns ||
        !std::all_of(matrix.entries.begin(), matrix.entries.end(), [](double x) { return std::isfinite(x); }))
        throw std::invalid_argument("Word fitting matrices need finite entries and valid bounded dimensions.");
}

double entry(WordFitMatrix matrix, std::size_t row, std::size_t column) {
    return matrix.entries[row * matrix.columns + column];
}

double checked(long double value) {
    const auto result = static_cast<double>(value);
    if (!std::isfinite(result)) throw std::overflow_error("An integrated word fit value exceeds binary64 range.");
    return result;
}

struct Window {
    std::size_t first = 0, last = 0;
    bool heldout = false;
};

std::vector<Window> makeWindows(WordFitMatrix samples, std::size_t width, WordFitResult& result,
                                const Account& account) {
    std::vector<Window> windows;
    std::set<std::uint64_t> trajectoryIds;
    for (std::size_t first = 0; first < samples.rows;) {
        const auto id = entry(samples, first, 0);
        const auto heldoutValue = entry(samples, first, 2);
        if (id <= 0 || id > 9007199254740991.0 || std::trunc(id) != id ||
            !trajectoryIds.insert(static_cast<std::uint64_t>(id)).second ||
            (heldoutValue != 0 && heldoutValue != 1))
            throw std::invalid_argument("Each trajectory needs a distinct, contiguous positive integer ID and a 0/1 holdout flag.");

        std::size_t end = first + 1;
        for (; end < samples.rows && entry(samples, end, 0) == id; ++end) {
            if (account) account(1);
            if (entry(samples, end, 2) != heldoutValue ||
                !(entry(samples, end, 1) > entry(samples, end - 1, 1)))
                throw std::invalid_argument("Time must increase within each trajectory and its holdout flag must be constant.");
        }
        if (end - first < 2) throw std::invalid_argument("Each trajectory needs at least two observations.");
        const bool heldout = heldoutValue == 1;
        if (heldout) ++result.heldoutTrajectories;
        else ++result.trainingTrajectories;
        for (auto begin = first; begin < end - 1;) {
            const auto last = std::min(begin + width, end - 1);
            windows.push_back({begin, last, heldout});
            if (heldout) ++result.heldoutWindows;
            else ++result.trainingWindows;
            begin = last;
        }
        first = end;
    }
    if (!result.trainingWindows) throw std::invalid_argument("Supply at least one training trajectory.");
    return windows;
}

struct Equations {
    Matrix dictionary;
    Vector increments;
};

void fillWindow(WordFitMatrix samples, WordFitMatrix words, WordFitMatrix offset,
                std::size_t dimensions, const Window& window, Equations& target,
                Index firstEquation, const Account& account) {
    std::vector<long double> integral(words.columns, 0);
    for (std::size_t coordinate = 0; coordinate < dimensions; ++coordinate) {
        const auto row = firstEquation + static_cast<Index>(coordinate);
        auto increment = static_cast<long double>(entry(samples, window.last, 3 + coordinate)) -
            entry(samples, window.first, 3 + coordinate);
        std::fill(integral.begin(), integral.end(), 0);
        for (auto sample = window.first; sample < window.last; ++sample) {
            const auto halfWidth = (static_cast<long double>(entry(samples, sample + 1, 1)) -
                                    entry(samples, sample, 1)) / 2;
            const auto left = sample * dimensions + coordinate;
            const auto right = left + dimensions;
            for (std::size_t word = 0; word < words.columns; ++word)
                integral[word] += halfWidth * (static_cast<long double>(entry(words, left, word)) +
                                               entry(words, right, word));
            if (!offset.entries.empty())
                increment -= halfWidth * (static_cast<long double>(entry(offset, sample, coordinate)) +
                                          entry(offset, sample + 1, coordinate));
            if (account) account(std::max<std::size_t>(1, words.columns / 4));
        }
        target.increments(row) = checked(increment);
        for (std::size_t word = 0; word < words.columns; ++word)
            target.dictionary(row, static_cast<Index>(word)) = checked(integral[word]);
    }
}

struct Fit {
    Vector scaledCoefficients;
    Vector singularValues;
    std::size_t rank = 0;
};

Fit solve(const Matrix& normalized, const Vector& target, std::span<const Index> columns,
          double rankTolerance, const Account& account) {
    Matrix active(normalized.rows(), static_cast<Index>(columns.size()));
    for (std::size_t i = 0; i < columns.size(); ++i)
        active.col(static_cast<Index>(i)) = normalized.col(columns[i]);
    if (account)
        account(static_cast<std::size_t>(normalized.rows()) * columns.size() * columns.size() / 64 + 1);
    Eigen::JacobiSVD<Matrix> svd(active, Eigen::ComputeThinU | Eigen::ComputeThinV);
    if (svd.info() != Eigen::Success) throw std::runtime_error("The word fit SVD failed to converge.");
    svd.setThreshold(rankTolerance);
    Fit fit{Vector::Zero(normalized.cols()), svd.singularValues(), static_cast<std::size_t>(svd.rank())};
    const Vector coefficient = svd.solve(target);
    for (std::size_t i = 0; i < columns.size(); ++i)
        fit.scaledCoefficients(columns[i]) = coefficient(static_cast<Index>(i));
    if (!fit.scaledCoefficients.allFinite())
        throw std::overflow_error("Nonfinite coefficient in the scaled word fit.");
    return fit;
}

struct Residual {
    double rms = 0, relative = 0;
};

Residual residual(const Matrix& design, const Vector& increment, const Vector& coefficient) {
    if (!increment.size()) return {};
    const Vector errors = design * coefficient - increment;
    if (!errors.allFinite()) throw std::overflow_error("Nonfinite residual in the word fit.");
    const double error = errors.stableNorm();
    const double reference = increment.stableNorm();
    if (!std::isfinite(error) || !std::isfinite(reference))
        throw std::overflow_error("The increment norm exceeds binary64 range.");
    return {error / std::sqrt(static_cast<double>(increment.size())),
            reference == 0 ? error : checked(static_cast<long double>(error) / reference)};
}

std::vector<Index> retainGroups(std::span<const Index> active, const Vector& scaledCoefficients,
                                 const WordFitOptions& options) {
    std::vector<Index> retained;
    std::map<std::uint32_t, double> scores;
    const auto group = [&](Index col) {
        return options.groups.empty() ? static_cast<std::uint32_t>(col) :
            options.groups[static_cast<std::size_t>(col)];
    };
    for (const auto column : active) {
        auto& score = scores[group(column)];
        score = std::hypot(score, scaledCoefficients(column));
    }
    double largest = 0;
    for (const auto& [id, score] : scores) {
        (void)id;
        largest = std::max(largest, score);
    }
    for (const auto column : active)
        if (scores[group(column)] >= largest * options.groupThreshold) retained.push_back(column);
    return retained;
}

}

WordFitResult fitWordTrajectories(WordFitMatrix samples, WordFitMatrix dictionary, WordFitMatrix offset,
                                  const WordFitOptions& options, const Account& account) {
    checkMatrix(samples);
    checkMatrix(dictionary);
    checkMatrix(offset);
    if (samples.rows < 2 || samples.rows > maxSamples || samples.columns < 4 ||
        samples.columns > 3 + maxStates || !dictionary.columns || dictionary.columns > maxWords)
        throw std::invalid_argument("Use 2..10000 observations, 1..16 coordinates and 1..32 dictionary columns.");
    const auto dimensions = samples.columns - 3;
    if (dictionary.rows != samples.rows * dimensions ||
        (!offset.entries.empty() && (offset.rows != samples.rows || offset.columns != dimensions)))
        throw std::invalid_argument("Align one dictionary row per sample coordinate and use a sample-by-coordinate offset.");

    if (options.window < 1 || options.window > 128 ||
        !(options.rankTolerance > 0 && options.rankTolerance < 1) ||
        !(options.fitTolerance >= 0 && options.fitTolerance <= 1) ||
        !(options.groupThreshold >= 0 && options.groupThreshold < 1) ||
        (!options.groups.empty() && options.groups.size() != dictionary.columns) ||
        (options.structuralRank && *options.structuralRank > dictionary.columns))
        throw std::invalid_argument("Invalid word fit window, tolerance, structural rank or group specification.");

    WordFitResult result;
    const auto windows = makeWindows(samples, options.window, result, account);
    const auto words = static_cast<Index>(dictionary.columns);
    const auto trainRows = static_cast<Index>(result.trainingWindows * dimensions);
    const auto heldoutRows = static_cast<Index>(result.heldoutWindows * dimensions);
    Equations train{Matrix(trainRows, words), Vector(trainRows)};
    Equations heldout{Matrix(heldoutRows, words), Vector(heldoutRows)};
    Index trainOffset = 0, heldoutOffset = 0;
    for (const auto& window : windows) {
        auto& row = window.heldout ? heldoutOffset : trainOffset;
        fillWindow(samples, dictionary, offset, dimensions, window, window.heldout ? heldout : train, row, account);
        row += static_cast<Index>(dimensions);
    }

    Matrix trainNormalized = train.dictionary;
    Vector scales(words);
    for (Index column = 0; column < words; ++column) {
        const auto norm = trainNormalized.col(column).stableNorm();
        if (!std::isfinite(norm)) throw std::overflow_error("The word-column norm exceeds binary64 range.");
        scales(column) = norm > 0 ? norm : 1;
        trainNormalized.col(column) /= scales(column);
    }
    std::vector<Index> active(dictionary.columns);
    std::iota(active.begin(), active.end(), Index(0));
    auto fit = solve(trainNormalized, train.increments, active, options.rankTolerance, account);
    result.rank = fit.rank;
    result.structuralRankConflict = options.structuralRank && result.rank > *options.structuralRank;
    result.normalizedSingularValues.assign(fit.singularValues.begin(), fit.singularValues.end());
    if (result.rank == dictionary.columns)
        result.normalizedReciprocalCondition = fit.singularValues(words - 1) / fit.singularValues(0);

    auto trainCheck = residual(trainNormalized, train.increments, fit.scaledCoefficients);
    if (options.groupThreshold > 0 && result.rank == dictionary.columns && !result.structuralRankConflict) {
        for (;;) {
            auto retained = retainGroups(active, fit.scaledCoefficients, options);
            if (retained.size() == active.size()) break;
            auto reduced = solve(trainNormalized, train.increments, retained, options.rankTolerance, account);
            const auto check = residual(trainNormalized, train.increments, reduced.scaledCoefficients);
            if (check.relative > options.fitTolerance) break;
            trainCheck = check;
            active = std::move(retained);
            fit = std::move(reduced);
        }
    }

    const Vector coefficients = fit.scaledCoefficients.cwiseQuotient(scales);
    if (!coefficients.allFinite()) throw std::overflow_error("The unscaled word-fit coefficient exceeds binary64 range.");
    const Vector reportedScaled = coefficients.cwiseProduct(scales);
    trainCheck = residual(trainNormalized, train.increments, reportedScaled);
    if (account) account(1);
    const auto heldoutCheck = residual(heldout.dictionary, heldout.increments, coefficients);
    result.coefficients.assign(coefficients.begin(), coefficients.end());
    result.columnScales.assign(scales.begin(), scales.end());
    for (const auto column : active) result.activeColumns.push_back(static_cast<double>(column + 1));
    result.selectedRank = fit.rank;
    result.trainingRms = trainCheck.rms;
    result.trainingRelativeResidual = trainCheck.relative;
    result.heldoutRms = heldoutCheck.rms;
    result.heldoutRelativeResidual = heldoutCheck.relative;
    result.trainingCompatible = trainCheck.relative <= options.fitTolerance;
    result.heldoutCompatible = result.heldoutWindows && heldoutCheck.relative <= options.fitTolerance;
    result.status = !result.trainingCompatible ? "model_mismatch" :
        result.structuralRankConflict ? "structural_rank_conflict" :
        result.rank < dictionary.columns ? "projection_only" :
        active.size() < dictionary.columns ? "fitted_sparse_candidate" : "fitted_full_rank";
    return result;
}

}

