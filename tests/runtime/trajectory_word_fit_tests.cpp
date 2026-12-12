#include "runtime/trajectory_word_fit.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace penta::research;

void check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}

struct Data {
    std::vector<double> samples, words, offset;
    std::size_t columns = 2;

    WordFitResult fit(const WordFitOptions& options) const {
        const auto rows = samples.size() / 5;
        return fitWordTrajectories({samples, rows, 5}, {words, 2 * rows, columns}, {offset, rows, 2}, options);
    }
};

Data dataset(bool duplicate = false, bool extra = false, bool trainPerturbation = false,
             bool heldoutPerturbation = false) {
    Data data;
    if (duplicate || extra) data.columns = 3;
    for (const int trajectory : {1, 2, 3}) {
        for (const double t : {0., .25, .75, 1.}) {
            const auto x = trajectory + 7 * t + t * t + (trainPerturbation ? t * t * t : 0);
            const auto y = -trajectory - 5 * t + 3 * t * t + (heldoutPerturbation && trajectory == 3 ? 3 * t : 0);
            data.samples.insert(data.samples.end(), {static_cast<double>(trajectory), t, trajectory == 3 ? 1. : 0., x, y});
            data.words.insert(data.words.end(), {1 + t, 0});
            if (duplicate || extra) data.words.push_back(duplicate ? 1 + t : t * t);
            data.words.insert(data.words.end(), {0, 1 - 2 * t});
            if (duplicate || extra) data.words.push_back(0);
            data.offset.insert(data.offset.end(), {5, -2});
        }
    }
    return data;
}

bool near(double a, double b) { return std::abs(a - b) < 1e-11; }

template<class F>
void reject(F function) {
    try { function(); }
    catch (const std::invalid_argument&) { return; }
    throw std::runtime_error("Expected invalid word fit input to be rejected.");
}

void tests() {
    WordFitOptions options;
    options.window = 2;
    auto data = dataset();
    const auto fitted = data.fit(options);
    check(fitted.status == "fitted_full_rank" && fitted.rank == 2 && fitted.selectedRank == 2 &&
          near(fitted.coefficients[0], 2) && near(fitted.coefficients[1], -3),
          "failed to recover planted multicomponent affine coefficients");
    check(fitted.trainingTrajectories == 2 && fitted.heldoutTrajectories == 1 &&
          fitted.trainingWindows == 4 && fitted.heldoutWindows == 2 &&
          fitted.trainingCompatible && fitted.heldoutCompatible &&
          fitted.trainingRms < 1e-12 && fitted.heldoutRms < 1e-12,
          "partial trailing windows or held-out increment validation were lost");

    const auto mismatch = dataset(false, false, true).fit(options);
    check(mismatch.status == "model_mismatch" && !mismatch.trainingCompatible && mismatch.trainingRelativeResidual > 1e-3,
          "a model that cannot reproduce the training increments must report its mismatch");
    const auto failedValidation = dataset(false, false, false, true).fit(options);
    check(failedValidation.trainingCompatible && !failedValidation.heldoutCompatible &&
          failedValidation.heldoutRelativeResidual > 1e-3,
          "the held-out path must be validated independently of the fitted training path");

    options.structuralRank = 2;
    const auto unresolved = dataset(true).fit(options);
    check(unresolved.status == "projection_only" && unresolved.rank == 2 &&
          near(unresolved.coefficients[0] + unresolved.coefficients[2], 2) &&
          near(unresolved.coefficients[1], -3) && !unresolved.structuralRankConflict,
          "duplicate dictionary columns need a reported projection, with no unique-coefficient claim");
    options.structuralRank = 1;
    check(data.fit(options).status == "structural_rank_conflict",
          "a supplied structural-rank conflict must be separate from fit residual");
    options.structuralRank.reset();
    options.window = 1;
    options.groupThreshold = .15;
    auto sparseData = dataset(false, true);
    const auto sparse = sparseData.fit(options);
    check(sparse.status == "fitted_sparse_candidate" && sparse.rank == 3 && sparse.selectedRank == 2 &&
          sparse.activeColumns == std::vector<double>({1, 2}) && sparse.coefficients[2] == 0 &&
          sparse.heldoutCompatible, "sparse selection should remove a genuinely unsupported independent word");
    options.groups = {1, 2, 2};
    const auto grouped = sparseData.fit(options);
    check(grouped.activeColumns == std::vector<double>({1, 2, 3}),
          "selection must retain or remove whole word groups together");

    // A single unknown contributes to both coordinates. The dictionary inputs
    // retain the shared coefficient in one column.
    const std::vector<double> samples{1, 0, 0, 0, 0, 1, 1, 0, 2, 4, 2, 0, 1, 1, 3, 2, 1, 1, 3, 7};
    const std::vector<double> words{1, 2, 1, 2, 1, 2, 1, 2};
    const auto shared = fitWordTrajectories({samples, 4, 5}, {words, 8, 1}, {}, {});
    check(shared.coefficients.size() == 1 && near(shared.coefficients[0], 2) && shared.heldoutCompatible,
          "one shared trajectory parameter must remain one coefficient");

    // The unscaled coefficient underflows in this fixture. Re-evaluate the
    // residual of the coefficient actually returned to the caller.
    const std::vector<double> tinyIncrements{1, 0, 0, 0, 1, 1, 0, 1e-310};
    const std::vector<double> largeWord{1e20, 1e20};
    const auto rounded = fitWordTrajectories({tinyIncrements, 2, 4}, {largeWord, 2, 1}, {}, {});
    check(rounded.coefficients[0] == 0 && !rounded.trainingCompatible,
          "fit compatibility must use the actual rounded coefficients");

    reject([&] {
        auto invalid = dataset();
        invalid.samples[6] = 0;
        (void)invalid.fit({});
    });
    reject([&] {
        auto invalid = dataset();
        invalid.samples[7] = 1;
        (void)invalid.fit({});
    });
    reject([&] {
        auto invalid = dataset();
        invalid.words[0] = std::numeric_limits<double>::quiet_NaN();
        (void)invalid.fit({});
    });
}
}

int main() {
    try {
        tests();
        std::cout << "Trajectory-integral word fitting passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

