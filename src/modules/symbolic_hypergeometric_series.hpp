#pragma once

#include "symbolic_gauss_series.hpp"

namespace penta::symbolic::core::hypergeometric_series {

using gauss_series::Coefficients;
using gauss_series::Json;
using gauss_series::Rational;
using gauss_series::checkCoefficient;
using gauss_series::maximumOrder;
using gauss_series::nonpositiveIntegerIndex;

inline Coefficients parameters(ScalarContext& context, const Json& input) {
    if (!input.is_array() || input.size() > 6)
        throw Error(1, "Use up to six exact parameters in each hypergeometric list.");
    Coefficients values;
    values.reserve(input.size());
    for (const auto& value : input)
        values.push_back(quadratic_field::rationalFromGraph(
            expressionGraph(context, quadratic_field::parseExact(context, value))));
    return values;
}

inline Json exactValues(const Coefficients& items) {
    Json output = Json::array();
    for (const auto& item : items) output.push_back(item.str());
    return output;
}

inline Rational productAt(ScalarContext& context, const Coefficients& factors, std::size_t index) {
    Rational result = 1;
    for (const auto& shift : factors) {
        context.tick();
        result *= Rational(index) + shift;
        checkCoefficient(result);
    }
    return result;
}

inline Coefficients eulerPolynomial(ScalarContext& context, const Coefficients& shifts) {
    Coefficients result{1};
    for (const auto& shift : shifts) {
        Coefficients next(result.size() + 1);
        for (std::size_t i = 0; i < result.size(); ++i) {
            context.tick(2);
            next[i] += shift * result[i];
            next[i + 1] += result[i];
            checkCoefficient(next[i]);
        }
        result = std::move(next);
    }
    return result;
}

inline Rational evaluateEuler(ScalarContext& context, const Coefficients& polynomial, std::size_t index) {
    Rational result = 0;
    for (auto it = polynomial.rbegin(); it != polynomial.rend(); ++it) {
        context.tick();
        result *= index;
        result += *it;
        checkCoefficient(result);
    }
    return result;
}

class EulerOperator {
public:
    EulerOperator(ScalarContext& context, const Coefficients& upper, const Coefficients& lower)
        : shifted_(eulerPolynomial(context, upper)) {
        Coefficients shifts{0};
        for (const auto& lowerParameter : lower) shifts.push_back(lowerParameter - 1);
        direct_ = eulerPolynomial(context, shifts);
    }

    Rational residual(ScalarContext& context, const Coefficients& series, std::size_t n) const {
        // Coefficient of z^(n+1) in [A(theta) - z B(theta)] u(z).
        Rational result = -evaluateEuler(context, shifted_, n) * series[n];
        if (n + 1 < series.size()) result += evaluateEuler(context, direct_, n+1) * series[n+1];
        checkCoefficient(result);
        return result;
    }

    void verify(ScalarContext& context, const Coefficients& series, std::size_t count) const {
        for (std::size_t n = 0; n < count; ++n)
            if (residual(context, series, n) != 0)
                throw Error(4, "The exact series did not satisfy the expanded Euler differential operator.");
    }

    int verifiedDegree(ScalarContext& context, const Coefficients& series, std::size_t displayOrder) const {
        const auto last = std::find_if(series.rbegin(),series.rend(),[](const Rational& x){return x!=0;});
        if (last == series.rend()) throw Error(4, "A normalized or free hypergeometric direction vanished.");
        const auto degree = static_cast<std::size_t>(series.rend()-last-1);
        if (degree > displayOrder || residual(context, series, degree) != 0) return -1;
        // The factors only preserve degree or increase it by one, so every later
        // coefficient of the residual is zero for this zero-tail candidate.
        return static_cast<int>(degree);
    }
private:
    Coefficients direct_;
    Coefficients shifted_;
};

struct Direction {
    std::size_t start;
    Coefficients coefficients;
};

inline std::string convergenceClass(const Coefficients& upper, const Coefficients& lower,
                                    std::size_t finalStart) {
    for (const auto& value : upper) {
        const auto index = nonpositiveIntegerIndex(value);
        if (index && *index >= finalStart) return "polynomial";
    }
    if (upper.size() <= lower.size()) return "entire";
    if (upper.size() == lower.size() + 1) return "unit_disk";
    return "divergent_formal";
}

inline Json execute(ScalarContext& context, const Json& request) {
    if (context.complex() || context.approximate())
        throw Error(1, "Hypergeometric series requires exact rational parameters.");
    if (request.contains("order") && !request.at("order").is_number_integer())
        throw Error(1, "Hypergeometric Taylor order must be an exact integer.");
    const auto order = request.value("order", std::size_t{16});
    if (order > maximumOrder) throw Error(1, "Hypergeometric Taylor order must be from 0 to 128.");
    const auto upper = parameters(context, request.at("upper"));
    const auto lower = parameters(context, request.at("lower"));
    if (!context.conditions().empty() || context.approximate())
        throw Error(1, "Hypergeometric parameters must be closed exact rationals with resolved domains.");

    std::vector<std::size_t> resonances;
    for (const auto& value : lower) {
        const auto index = nonpositiveIntegerIndex(value);
        if (!index) continue;
        if (*index >= maximumOrder)
            throw Error(7, "Hypergeometric resonance indices must be from 0 to 127.");
        resonances.push_back(index->convert_to<std::size_t>());
    }
    std::sort(resonances.begin(), resonances.end());
    resonances.erase(std::unique(resonances.begin(), resonances.end()), resonances.end());
    const auto finalStart = resonances.empty() ? 0 : resonances.back() + 1;
    const auto top = std::max(order, finalStart);
    const EulerOperator op(context, upper, lower);
    Coefficients particular(top+1);
    particular.front() = 1;
    std::vector<Direction> freeDirections;
    Json eliminated = Json::array();
    Json report = {{"execution","completed"},{"representation","exact_hypergeometric_recurrence"},
                   {"coverage","normalized_formal_series_at_zero"},{"evidence","exact_identity_checked"},
                   {"certificate_version",1},{"conditions",Json::array()},{"series_variable","z"},{"order",order},
                   {"upper",exactValues(upper)},{"lower",exactValues(lower)},
                   {"equation","[theta*product_j(theta+b[j]-1)-z*product_i(theta+a[i])]*u=0, theta=z*d/dz"},
                   {"recurrence","(n+1)*product_j(n+b[j])*u[n+1]=product_i(n+a[i])*u[n]"},
                   {"resonance_count",resonances.size()},{"resonances",resonances},{"obstruction_index",-1}};
    for (std::size_t n = 0; n < top; ++n) {
        const auto right = productAt(context, upper, n);
        const Rational left = Rational(n+1) * productAt(context, lower, n);
        checkCoefficient(left);
        if (left != 0) {
            particular[n+1] = right * particular[n] / left;
            checkCoefficient(particular[n+1]);
            if (!freeDirections.empty()) {
                auto& active = freeDirections.back().coefficients;
                active[n+1] = right * active[n] / left;
                checkCoefficient(active[n+1]);
            }
            continue;
        }
        if (right * particular[n] != 0) {
            op.verify(context, particular, n);
            const auto obstruction = op.residual(context, particular, n);
            if (obstruction != -right * particular[n])
                throw Error(4, "The hypergeometric obstruction failed independent verification.");
            report["outcome"] = "resonant_obstruction";
            report["verification"] = "exact_obstruction_verified";
            report["verified_orders"] = n;
            report["obstruction_index"] = n;
            report["compatibility_residual"] = obstruction.str();
            report["convergence"] = "no_normalized_series";
            report["text"] = "An exact coefficient equation obstructs the normalized series at zero.";
            return report;
        }
        // Only the most recent free direction can reach the current coefficient.
        // A new pole either forces that seed to zero or leaves its finite column free.
        if (!freeDirections.empty() && right * freeDirections.back().coefficients[n] != 0) {
            const auto& blocked = freeDirections.back();
            const auto residual = op.residual(context, blocked.coefficients, n);
            if (residual != -right * blocked.coefficients[n])
                throw Error(4, "A hypergeometric free-direction constraint failed verification.");
            eliminated.push_back({{"start",blocked.start},{"at_order",n},{"residual",residual.str()}});
            freeDirections.pop_back();
        }
        Direction next{n+1,Coefficients(top+1)};
        next.coefficients[next.start] = 1;
        freeDirections.push_back(std::move(next));
    }

    op.verify(context, particular, top);
    const int degree = op.verifiedDegree(context, particular, order);
    auto columnStarts = Json::array();
    auto columnDegrees = Json::array();
    for (const auto& direction : freeDirections) {
        op.verify(context, direction.coefficients, top);
        columnStarts.push_back(direction.start);
        columnDegrees.push_back(op.verifiedDegree(context, direction.coefficients, order));
    }
    report["outcome"] = !resonances.empty() ? "resonant_family" :
                         degree >= 0 ? "terminating_polynomial" : "regular_truncation";
    report["verification"] = "exact_residual_verified";
    report["verified_orders"] = top;
    report["polynomial_degree"] = degree;
    report["convergence"] = convergenceClass(upper, lower, finalStart);
    report["free_count"] = freeDirections.size();
    report["free_starts"] = std::move(columnStarts);
    report["free_polynomial_degrees"] = std::move(columnDegrees);
    report["eliminated_free_directions"] = std::move(eliminated);
    report["rows"] = order + 1;
    report["columns"] = freeDirections.size() + 1;

    auto entries = Json::array();
    for (std::size_t n = 0; n <= order; ++n) {
        entries.push_back(context.source(context.rational(particular[n].str())));
        for (const auto& direction : freeDirections)
            entries.push_back(context.source(context.rational(direction.coefficients[n].str())));
    }
    report["entries"] = std::move(entries);
    report["text"] = !resonances.empty() ? "Verified the normalized hypergeometric coefficient family at every resonance." :
                     degree >= 0 ? "Verified a terminating hypergeometric polynomial." :
                     "Verified exact normalized hypergeometric coefficients.";
    return report;
}

} // namespace penta::symbolic::core::hypergeometric_series
