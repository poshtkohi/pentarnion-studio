#include "symbolic_polynomials.hpp"
#include "symbolic_flint.hpp"
#include "symbolic_predicates.hpp"
#include "symbolic_modular_matrix.hpp"
#include "symbolic_quadratic_field.hpp"

#include <boost/multiprecision/cpp_int.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>

#ifdef PENTA_HAVE_FLINT
#include <flint/fmpq_mpoly_factor.h>
#include <flint/nmod_mpoly_factor.h>
#include <flint/fmpq_mat.h>
#include <flint/fmpq_poly.h>
#include <flint/fmpz_poly.h>
#include <flint/qqbar.h>
#endif
#include <numeric>
#include <set>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace penta::symbolic::core {
namespace {
using Json = nlohmann::json;
using Integer = boost::multiprecision::cpp_int;
using Rational = boost::multiprecision::cpp_rational;
#include "symbolic_polynomial_order.inc"

using Polynomial = std::map<Monomial, Rational, MonomialOrder>;

void checkCoefficient(const Rational& value) {
    const Integer n = abs(numerator(value));
    if ((n != 0 && boost::multiprecision::msb(n) >= 4096) ||
        boost::multiprecision::msb(denominator(value)) >= 4096)
        throw Error(7, "A rational polynomial coefficient exceeds 4096 bits.");
}

struct Division {
    std::vector<Polynomial> quotients;
    Polynomial remainder;
};

class Ring {
public:
    Ring(ScalarContext& scalarContext, const Json& request)
        : context(scalarContext), order(parseOrder(request)), ids(request.at("variables").get<std::vector<std::string>>()) {
        if (request.value("coefficient_domain", std::string("Q")) != "Q")
            throw Error(1, "This native polynomial operation requires the exact rational coefficient field Q.");
        if (ids.empty() || ids.size() > maxVariables)
            throw Error(1, "Native exact rational polynomials require 1..8 indeterminates.");
        if (std::set<std::string>(ids.begin(), ids.end()).size() != ids.size())
            throw Error(1, "Polynomial indeterminates must be distinct.");
        for (const auto& id : ids) variables.push_back(context.variable(id));
    }

    Polynomial zero() const { return Polynomial(MonomialOrder{order}); }
    Polynomial constant(const Rational& value) {
        auto out = zero();
        addTerm(out, {}, value);
        return out;
    }

    void addTerm(Polynomial& out, const Monomial& monomial, const Rational& value) {
        context.tick();
        if (value == 0) return;
        auto [position, inserted] = out.try_emplace(monomial, 0);
        (void)inserted;
        position->second += value;
        checkCoefficient(position->second);
        if (position->second == 0) out.erase(position);
        if (out.size() > maxTerms) throw Error(7, "A sparse polynomial exceeds 4096 terms.");
    }

    void addScaled(Polynomial& out, const Polynomial& input, const Monomial& monomial,
                   const Rational& scale) {
        if (scale == 0) return;
        for (const auto& [exponents, coefficient] : input)
            addTerm(out, productMonomial(exponents, monomial), coefficient * scale);
    }

    Polynomial multiply(const Polynomial& a, const Polynomial& b) {
        auto out = zero();
        for (const auto& [exponents, coefficient] : a) addScaled(out, b, exponents, coefficient);
        return out;
    }

    Polynomial power(Polynomial base, unsigned p) {
        auto out = constant(1);
        for (; p > 0; p /= 2) {
            if (p % 2 == 1) out = multiply(out, base);
            if (p > 1) base = multiply(base, base);
        }
        return out;
    }

    Polynomial derivative(const Polynomial& polynomial, std::size_t variable) {
        auto out = zero();
        for (const auto& [monomial, coefficient] : polynomial) {
            context.tick();
            if (monomial[variable] == 0) continue;
            auto exponent = monomial;
            --exponent[variable];
            addTerm(out, exponent, coefficient * monomial[variable]);
        }
        return out;
    }

    Rational reciprocal(const Rational& coefficient) const { return Rational(1) / coefficient; }

    Polynomial monic(const Polynomial& polynomial) {
        if (polynomial.empty()) return zero();
        auto out = zero();
        addScaled(out, polynomial, {}, Rational(1) / polynomial.rbegin()->second);
        return out;
    }

    Division divide(Polynomial dividend, const std::vector<Polynomial>& divisors) {
        Division result{std::vector<Polynomial>(divisors.size(), zero()), zero()};
        if (std::any_of(divisors.begin(), divisors.end(), [](const auto& divisor) { return divisor.empty(); }))
            throw Error(2, "Polynomial division by a zero polynomial.");
        while (!dividend.empty()) {
            context.tick(divisors.size() + 1);
            const auto [monomial, coefficient] = *dividend.rbegin();
            bool reduced = false;
            for (std::size_t i = 0; i < divisors.size(); ++i) {
                const auto& [denominatorDegree, denominatorCoefficient] = *divisors[i].rbegin();
                if (!divides(denominatorDegree, monomial)) continue;
                const auto quotient = quotientMonomial(monomial, denominatorDegree);
                const Rational scale = coefficient / denominatorCoefficient;
                addTerm(result.quotients[i], quotient, scale);
                addScaled(dividend, divisors[i], quotient, -scale);
                reduced = true;
                break;
            }
            if (!reduced) {
                dividend.erase(monomial);
                addTerm(result.remainder, monomial, coefficient);
            }
        }
        return result;
    }

    Polynomial gcd(Polynomial a, Polynomial b) {
        while (!b.empty()) {
            context.tick();
            auto remainder = divide(std::move(a), {b}).remainder;
            a = std::move(b);
            b = std::move(remainder);
        }
        return monic(a);
    }

    Polynomial exactQuotient(Polynomial dividend, const Polynomial& divisor) {
        auto division = divide(std::move(dividend), {divisor});
        if (!division.remainder.empty()) throw Error(4, "Internal exact polynomial quotient verification failed.");
        return std::move(division.quotients.front());
    }

    Polynomial fromGraph(const Json& graph) {
        context.tick();
        const auto kind = graph.at("kind").get<std::string>();
        if (kind == "rational") return constant(readRational(graph));
        if (kind == "symbol") {
            const auto id = graph.at("id").get<std::string>();
            const auto where = std::find(ids.begin(), ids.end(), id);
            if (where == ids.end())
                throw Error(1, "A polynomial coefficient is an unbound symbol. Add it as an indeterminate or substitute an exact rational.");
            Monomial monomial{};
            monomial[static_cast<std::size_t>(where - ids.begin())] = 1;
            auto out = zero();
            addTerm(out, monomial, 1);
            return out;
        }
        if (kind != "call") throw Error(1, "This expression is outside the exact rational polynomial domain.");
        const auto& args = graph.at("args");
        const auto operation = graph.at("name").get<std::string>();
        if (operation == "pow" && args.size() == 2) {
            const int exponent = readExponent(args.at(1));
            if (exponent < 0) throw Error(1, "A polynomial needs nonnegative integral exponents.");
            return power(fromGraph(args.at(0)), static_cast<unsigned>(exponent));
        }
        if (operation == "add" && !args.empty()) {
            auto out = zero();
            for (const auto& arg : args) addScaled(out, fromGraph(arg), {}, 1);
            return out;
        }
        if (operation == "mul" && !args.empty()) {
            auto out = constant(1);
            for (const auto& arg : args) out = multiply(out, fromGraph(arg));
            return out;
        }
        if (operation == "neg" && args.size() == 1) {
            auto out = zero();
            addScaled(out, fromGraph(args.at(0)), {}, -1);
            return out;
        }
        throw Error(1, "An unsupported operation is outside the exact rational polynomial domain.");
    }

    struct Fraction { Polynomial numerator; Polynomial denominator; };
    Fraction fraction(const Json& graph) {
        context.tick();
        if (graph.at("kind") != "call") return {fromGraph(graph), constant(1)};
        const auto& args = graph.at("args");
        const auto operation = graph.at("name").get<std::string>();
        if (operation == "pow" && args.size() == 2) {
            auto ratio = fraction(args.at(0));
            const auto exponent = readExponent(args.at(1));
            if (exponent < 0) std::swap(ratio.numerator, ratio.denominator);
            if (ratio.denominator.empty()) throw Error(2, "A rational function has a zero denominator.");
            const auto magnitude = static_cast<unsigned>(std::abs(exponent));
            return {power(std::move(ratio.numerator), magnitude), power(std::move(ratio.denominator), magnitude)};
        }
        if (operation == "div" && args.size() == 2) {
            auto bottom = fraction(args.at(1));
            auto top = fraction(args.at(0));
            if (bottom.numerator.empty()) throw Error(2, "A rational function has a zero denominator.");
            return {multiply(top.numerator, bottom.denominator), multiply(top.denominator, bottom.numerator)};
        }
        if (operation == "neg" && args.size() == 1) {
            auto value = fraction(args.at(0));
            Polynomial negative = zero();
            addScaled(negative, value.numerator, {}, -1);
            return {std::move(negative), std::move(value.denominator)};
        }
        if ((operation == "add" || operation == "mul") && !args.empty()) {
            auto out = fraction(args.at(0));
            for (std::size_t i = 1; i < args.size(); ++i) {
                auto right = fraction(args.at(i));
                if (operation == "mul") out.numerator = multiply(out.numerator, right.numerator);
                else {
                    auto numer = multiply(out.numerator, right.denominator);
                    addScaled(numer, multiply(right.numerator, out.denominator), {}, 1);
                    out.numerator = std::move(numer);
                }
                out.denominator = multiply(out.denominator, right.denominator);
            }
            return out;
        }
        return {fromGraph(graph), constant(1)};
    }

    Expr expression(const Polynomial& polynomial) {
        if (polynomial.empty()) return context.integer(0);
        std::vector<Expr> terms;
        terms.reserve(polynomial.size());
        for (const auto& [monomial, coefficient] : polynomial) {
            auto term = context.rational(coefficient.str());
            for (std::size_t i = 0; i < ids.size(); ++i)
                if (monomial[i]) term = context.mul(term, context.pow(variables[i], monomial[i]));
            terms.push_back(std::move(term));
        }
        while (terms.size() > 1) {
            std::size_t write = 0;
            for (std::size_t read = 0; read < terms.size(); read += 2) {
                auto term = read + 1 == terms.size() ? terms[read] : context.add(terms[read], terms[read + 1]);
                terms[write++] = std::move(term);
            }
            terms.resize(write);
        }
        return terms.front();
    }

    std::string source(const Polynomial& polynomial) { return context.source(expression(polynomial)); }
    Json sources(const std::vector<Polynomial>& polynomials) {
        Json out = Json::array();
        for (const auto& polynomial : polynomials) out.push_back(source(polynomial));
        return out;
    }

    Polynomial polynomial(const Json& text) { return fromGraph(graph(text)); }
    std::vector<Polynomial> polynomials(const Json& array, std::size_t limit = maxGenerators) {
        if (!array.is_array() || array.size() > limit)
            throw Error(1, "Invalid or oversized polynomial input list.");
        std::vector<Polynomial> out;
        for (const auto& item : array) out.push_back(polynomial(item));
        return out;
    }

    Json graph(const Json& text) {
        if (!text.is_string()) throw Error(1, "Expected canonical symbolic scalar source.");
        return expressionGraph(context, context.parse(text.get_ref<const std::string&>()));
    }

    ScalarContext& context;
    Order order;
    std::vector<std::string> ids;

private:
    static Rational readRational(const Json& number) {
        return Rational(Integer(number.at("numerator").get<std::string>())) /
            Integer(number.at("denominator").get<std::string>());
    }
    static int readExponent(const Json& graph) {
        if (graph.at("kind") != "rational")
            throw Error(1, "Exact polynomial powers need an integral exponent.");
        const auto p = readRational(graph);
        if (denominator(p) != 1)
            throw Error(1, "Exact polynomial powers need an integral exponent.");
        if (p < -static_cast<int>(maxDegree) || p > maxDegree)
            throw Error(7, "Exact polynomial exponent exceeds 128.");
        return numerator(p).convert_to<int>();
    }

    std::vector<Expr> variables;
};

Json status(std::string_view verification, std::string_view coverage) {
    return {{"execution", "completed"}, {"representation", "exact_expression"},
            {"verification", verification}, {"coverage", coverage},
            {"provider", {{"name", "studio_native_rational_polynomials"}, {"version", "1"}}},
            {"coefficient_domain", "Q"}};
}

Json result(Ring& ring, const std::vector<Polynomial>& polys, std::string_view verification = "unchecked",
            std::string_view coverage = "complete_within_stated_domain_or_search_class") {
    auto value = status(verification, coverage);
    value["entries"] = ring.sources(polys);
    value["rows"] = polys.size();
    value["columns"] = 1;
    value["variables"] = ring.ids;
    return value;
}

#include "symbolic_verified_groebner.inc"
using Groebner = GroebnerResult<Polynomial>;
#include "symbolic_analytic_zero.inc"

Rational scalarPower(Ring& ring, Rational a, unsigned power) {
    Rational out = 1;
    for (; power > 0; power /= 2) {
        ring.context.tick();
        if (power % 2 == 1) {
            out *= a;
            checkCoefficient(out);
        }
        if (power > 1) {
            a *= a;
            checkCoefficient(a);
        }
    }
    return out;
}

Rational resultant(Ring& ring, Polynomial a, Polynomial b) {
    Rational out = 1;
    while (!a.empty() && !b.empty()) {
        ring.context.tick();
        const auto m = degree(a.rbegin()->first), n = degree(b.rbegin()->first);
        if (n == 0) {
            out *= scalarPower(ring, b.rbegin()->second, m);
            checkCoefficient(out);
            return out;
        }
        auto remainder = ring.divide(std::move(a), {b}).remainder;
        if (remainder.empty()) return 0;
        const auto r = degree(remainder.rbegin()->first);
        out *= scalarPower(ring, b.rbegin()->second, m - r);
        if ((m * n) % 2 == 1) out = -out;
        checkCoefficient(out);
        a = std::move(b);
        b = std::move(remainder);
    }
    return 0;
}

Json squareFree(Ring& ring, const Polynomial& input) {
    if (input.empty()) throw Error(1, "The zero polynomial has no finite square-free decomposition.");
    const auto unit = input.rbegin()->second;
    auto f = ring.monic(input);
    auto repeated = ring.gcd(f, ring.derivative(f, 0));
    auto squarefree = ring.exactQuotient(f, repeated);
    std::vector<Polynomial> factors;
    Json multiplicities = Json::array();
    auto recomposed = ring.constant(unit);
    for (unsigned i = 1; degree(squarefree.rbegin()->first) > 0; ++i) {
        ring.context.tick();
        const auto remaining = ring.gcd(squarefree, repeated);
        auto factor = ring.exactQuotient(squarefree, remaining);
        if (degree(factor.rbegin()->first) > 0) {
            recomposed = ring.multiply(recomposed, ring.power(factor, i));
            factors.push_back(std::move(factor));
            multiplicities.push_back(i);
        }
        squarefree = remaining;
        repeated = ring.exactQuotient(std::move(repeated), remaining);
    }
    if (recomposed != input) throw Error(4, "Square-free decomposition did not multiply back to its input.");
    auto out = result(ring, factors, "algebraic_certificate_verified");
    out["unit"] = unit.str();
    out["multiplicities"] = std::move(multiplicities);
    return out;
}

using ExactRows = std::vector<std::vector<Rational>>;
struct Kernel {
    std::size_t rank = 0;
    ExactRows basis;
    std::vector<std::size_t> freeColumns;
};

Kernel exactKernel(Ring& ring, ExactRows a, std::size_t columns) {
    std::vector<std::size_t> pivots;
    for (std::size_t column = 0; column < columns && pivots.size() < a.size(); ++column) {
        ring.context.tick(a.size());
        const auto row = pivots.size();
        auto pivot = row;
        while (pivot < a.size() && a[pivot][column] == 0) ++pivot;
        if (pivot == a.size()) continue;
        std::swap(a[row], a[pivot]);
        const auto scale = a[row][column];
        for (std::size_t c = column; c < columns; ++c) {
            ring.context.tick();
            a[row][c] /= scale;
            checkCoefficient(a[row][c]);
        }
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (i == row || a[i][column] == 0) continue;
            const auto factor = a[i][column];
            for (std::size_t c = column; c < columns; ++c) {
                ring.context.tick();
                a[i][c] -= factor * a[row][c];
                checkCoefficient(a[i][c]);
            }
        }
        pivots.push_back(column);
    }
    Kernel kernel{pivots.size(), {}, {}};
    for (std::size_t free = 0; free < columns; ++free) {
        if (std::binary_search(pivots.begin(), pivots.end(), free)) continue;
        ring.context.tick(columns);
        std::vector<Rational> vector(columns, 0);
        vector[free] = 1;
        for (std::size_t i = 0; i < pivots.size(); ++i) vector[pivots[i]] = -a[i][free];
        kernel.freeColumns.push_back(free);
        kernel.basis.push_back(std::move(vector));
    }
    return kernel;
}

std::vector<Monomial> ansatz(Ring& ring, unsigned limit) {
    std::vector<Monomial> monomials;
    Monomial next{};
    const auto monomialsOfDegree = [&](const auto& recurse, std::size_t coordinate, unsigned remaining) -> void {
        ring.context.tick();
        if (coordinate + 1 == ring.ids.size()) {
            next[coordinate] = static_cast<std::uint8_t>(remaining);
            if (monomials.size() >= 512) throw Error(7, "First integral ansatz exceeds 512 nonconstant monomials.");
            monomials.push_back(next);
            return;
        }
        for (unsigned n = 0; n <= remaining; ++n) {
            next[coordinate] = static_cast<std::uint8_t>(n);
            recurse(recurse, coordinate + 1, remaining - n);
        }
    };
    for (unsigned d = 1; d <= limit; ++d) monomialsOfDegree(monomialsOfDegree, 0, d);
    return monomials;
}

Polynomial lieDerivative(Ring& ring, const Polynomial& candidate, const std::vector<Polynomial>& field) {
    auto derivative = ring.zero();
    for (std::size_t i = 0; i < field.size(); ++i)
        ring.addScaled(derivative, ring.multiply(ring.derivative(candidate, i), field[i]), {}, 1);
    return derivative;
}

#include "symbolic_observable_ode.inc"
#include "symbolic_ode_taylor.inc"
#include "symbolic_regional_lyapunov.inc"
#include "symbolic_periodic_lyapunov.inc"
#include "symbolic_diagonal_lyapunov_search.inc"
#include "symbolic_nondimensional_ode.inc"
#include "symbolic_ito_transform.inc"

Json firstIntegrals(Ring& ring, const std::vector<Polynomial>& field, unsigned limit) {
    if (field.size() != ring.ids.size() || limit < 1 || limit > 4)
        throw Error(1, "first_integrals needs one rational polynomial per indeterminate and degree 1..4.");
    const auto terms = ansatz(ring, limit);
    std::map<Monomial, std::vector<Rational>> coefficients;
    for (std::size_t i = 0; i < terms.size(); ++i) {
        auto candidate = ring.zero();
        ring.addTerm(candidate, terms[i], 1);
        for (const auto& [monomial, coefficient] : lieDerivative(ring, candidate, field)) {
            const auto row = coefficients.find(monomial);
            if (row != coefficients.end()) {
                row->second[i] = coefficient;
                continue;
            }
            if ((coefficients.size() + 1) * terms.size() > 131072)
                throw Error(7, "Exact first-integral coefficient system exceeds 131072 entries.");
            coefficients.emplace(monomial, std::vector<Rational>(terms.size(), 0)).first->second[i] = coefficient;
        }
    }
    ExactRows rows;
    for (auto& [monomial, values] : coefficients) {
        (void)monomial;
        rows.push_back(std::move(values));
    }
    const auto count = rows.size();
    auto nullspace = exactKernel(ring, std::move(rows), terms.size());
    std::vector<Polynomial> invariants;
    for (const auto& basis : nullspace.basis) {
        auto candidate = ring.zero();
        for (std::size_t i = 0; i < terms.size(); ++i) ring.addTerm(candidate, terms[i], basis[i]);
        if (candidate.empty() || !lieDerivative(ring, candidate, field).empty())
            throw Error(4, "Internal exact first-integral residual verification failed.");
        invariants.push_back(std::move(candidate));
    }
    auto value = result(ring, invariants, "exact_residual_verified");
    value["degree"] = limit;
    value["equations"] = count;
    value["ansatz_size"] = terms.size();
    value["rank"] = nullspace.rank;
    value["nullity"] = nullspace.basis.size();
    value["search_scope"] = "All nonconstant polynomial first integrals of total degree at most the stated degree, modulo constants, over Q for the supplied fixed field.";
    return value;
}



class CaseReport {
public:
    CaseReport(Ring& ring, const Json& request) : ring_(ring), names_(request.value("names", Names{})) {}

    Json condition(std::string_view relation, const Polynomial& polynomial) const {
        const auto expression = ring_.expression(polynomial);
        return {{"relation", relation},
                {"expression", ring_.context.source(expression)},
                {"text", ring_.context.plain(expression, names_)},
                {"latex", ring_.context.latex(expression, names_)}};
    }

    void append(Json branch) {
        const auto& conditions = branch.at("conditions");
        if (!text_.empty()) {
            text_ += "\n";
            latex_ += "\\\\";
        }
        if (conditions.empty()) {
            text_ += "All parameters";
            latex_ += "\\text{All parameters}";
        }
        for (std::size_t i = 0; i < conditions.size(); ++i) {
            if (i) {
                text_ += ", ";
                latex_ += ",\\quad ";
            }
            const auto& guard = conditions.at(i);
            text_ += guard.at("text").get_ref<const std::string&>();
            latex_ += guard.at("latex").get_ref<const std::string&>();
            const auto relation = guard.at("relation").get<std::string>();
            if (relation == "nonzero") {
                text_ += " != 0";
                latex_ += "\\ne 0";
            } else if (relation == "positive") {
                text_ += " > 0";
                latex_ += ">0";
            } else if (relation == "negative") {
                text_ += " < 0";
                latex_ += "<0";
            } else {
                text_ += " = 0";
                latex_ += "=0";
            }
        }
        const auto& summary = branch.at("summary").get_ref<const std::string&>();
        text_ += "  " + summary;
        latex_ += " &\\quad\\text{" + summary + '}';
        branches_.push_back(std::move(branch));
    }

    Json finish(Json result) {
        result["cases"] = std::move(branches_);
        result["text"] = std::move(text_);
        result["latex"] = "\\begin{aligned}" + latex_ + "\\end{aligned}";
        result["evidence"] = "exact_identity_checked";
        result["case_coverage"] = "complete_for_declared_scope";
        return result;
    }

private:
    Ring& ring_;
    Names names_;
    Json branches_ = Json::array();
    std::string text_, latex_;
};

bool constantPolynomial(const Polynomial& p) {
    return p.empty() || (p.size() == 1 && p.begin()->first == Monomial{});
}

Rational constantCoefficient(const Polynomial& p) {
    const auto entry = p.find(Monomial{});
    return entry == p.end() ? Rational(0) : entry->second;
}

bool checkCaseRelation(std::string_view relation, const Rational& value) {
    if (relation == "nonzero") return value != 0;
    if (relation == "positive") return value > 0;
    if (relation == "negative") return value < 0;
    return value == 0;
}

Rational exactAt(Ring& ring, const Polynomial& p, std::span<const Rational> point, std::size_t offset = 0) {
    Rational sum = 0;
    for (const auto& [exponents, coefficient] : p) {
        auto product = coefficient;
        for (std::size_t j = 0; j < point.size(); ++j) {
            for (unsigned i = 0; i < exponents[offset + j]; ++i) {
                ring.context.tick();
                product *= point[j];
                checkCoefficient(product);
            }
        }
        sum += product;
        checkCoefficient(sum);
    }
    return sum;
}

std::optional<std::vector<Rational>> exactCasePoint(Ring& ring, const Json& request, std::size_t count) {
    const auto supplied = request.find("rhs");
    if (supplied == request.end()) return {};
    const auto values = ring.polynomials(*supplied, count);
    if (values.size() != count) throw Error(1, "Case specialization needs one exact rational per parameter.");
    std::vector<Rational> point;
    point.reserve(count);
    for (const auto& value : values) {
        if (!constantPolynomial(value)) throw Error(1, "Case specialization coordinates must be exact rationals.");
        point.push_back(constantCoefficient(value));
    }
    return point;
}

Json lowDegreeCases(Ring& ring, const Json& request, bool quadratic) {
    const auto coefficients = ring.polynomials(request.at("entries"));
    if (coefficients.size() != (quadratic ? 3u : 2u))
        throw Error(1, quadratic ? "quadratic_cases expects [a;b;c] for a*x^2+b*x+c=0."
                                  : "linear_cases expects [a;b] for a*x=b.");
    const auto point = exactCasePoint(ring, request, ring.ids.size());
    const auto& a = coefficients[0];
    const auto& b = coefficients[1];
    CaseReport report(ring, request);
    auto outputs = coefficients;
    using Guard = std::pair<std::string_view, const Polynomial&>;
    const auto append = [&](std::initializer_list<Guard> guards, std::string_view summary,
                            std::optional<unsigned> distinct, std::optional<unsigned> multiplicity,
                            std::string_view kind, std::string solution = {}) {
        Json conditions = Json::array();
        for (const auto& [relation, p] : guards) {
            if (point || constantPolynomial(p)) {
                const auto value = point ? exactAt(ring, p, *point) : constantCoefficient(p);
                if (!checkCaseRelation(relation, value)) return;
                if (constantPolynomial(p)) continue;
            }
            conditions.push_back(report.condition(relation, p));
        }
        Json item{{"conditions", std::move(conditions)}, {"summary", summary}, {"root_set", kind}};
        item["distinct_real_roots"] = distinct ? Json(*distinct) : Json();
        item["multiplicity"] = multiplicity ? Json(*multiplicity) : Json();
        if (!solution.empty()) item["solution"] = solution;
        report.append(std::move(item));
    };
    if (quadratic) {
        const auto& c = coefficients[2];
        auto discriminant = ring.multiply(b, b);
        ring.addScaled(discriminant, ring.multiply(a, c), {}, -4);
        outputs.push_back(discriminant);
        append({{"nonzero", a}, {"positive", discriminant}}, "Two simple roots", 2, 1, "finite");
        append({{"nonzero", a}, {"zero", discriminant}}, "One double root", 1, 2, "finite");
        append({{"nonzero", a}, {"negative", discriminant}}, "No real roots", 0, {}, "empty");
        append({{"zero", a}, {"nonzero", b}}, "One linear root", 1, 1, "finite");
        append({{"zero", a}, {"zero", b}, {"nonzero", c}}, "No real roots", 0, {}, "empty");
        append({{"zero", a}, {"zero", b}, {"zero", c}}, "Every real value is a root", {}, {}, "all_real");
    } else {
        append({{"nonzero", a}}, "One solution", 1, 1, "finite", "(" + ring.source(b) + ")/(" + ring.source(a) + ")");
        append({{"zero", a}, {"nonzero", b}}, "No solution", 0, {}, "empty");
        append({{"zero", a}, {"zero", b}}, "Every real value is a solution", {}, {}, "all_real");
    }
    if (point) {
        for (auto& output : outputs) output = ring.constant(exactAt(ring, output, *point));
    }
    auto answer = result(ring, outputs, "exact_coefficient_classification");
    answer["specialized"] = point.has_value();
    answer["branch_feasibility"] = point ? "exact_at_supplied_point" : "symbolic_guards";
    answer["search_scope"] = quadratic ?
        "Disjoint real-root counts for any degree-at-most-two polynomial with declared exact parameter coefficients; guard feasibility for arbitrary coefficient dependencies is unevaluated."
        : "Exhaustive guarded classification of one linear equation over the reals.";
    return report.finish(std::move(answer));
}

Json diagonalFirstIntegralCases(Ring& ring, const Json& request) {
    const auto stateCount = request.value("state_count", std::size_t{0});
    const auto limit = request.value("degree", 2u);
    if (!stateCount || stateCount > 3 || stateCount >= ring.ids.size() || limit < 1 || limit > 2)
        throw Error(1, "Diagonal integral cases need 1..3 state symbols, at least one parameter, and degree 1..2.");
    const auto rates = ring.polynomials(request.at("entries"));
    if (rates.size() != stateCount) throw Error(1, "Supply one rate polynomial per diagonal state.");
    const auto parameterCount = ring.ids.size() - stateCount;
    const auto point = exactCasePoint(ring, request, parameterCount);
    const auto states = std::vector<std::string>(ring.ids.begin(), ring.ids.begin() + stateCount);
    const auto parameters = std::vector<std::string>(ring.ids.begin() + stateCount, ring.ids.end());
    Ring stateRing(ring.context, {{"variables", states}, {"order", request.value("order", std::string("lex"))}});
    const auto terms = ansatz(stateRing, limit);
    const auto linearRow = [&](const Polynomial& p) {
        std::vector<Rational> row(parameterCount + 1);
        for (const auto& [exponents, coefficient] : p) {
            if (degree(exponents) > 1 ||
                std::any_of(exponents.begin(), exponents.begin() + stateCount, [](auto n) { return n != 0; }))
                throw Error(1, "Diagonal rates must be affine in the declared parameters, independent of every state.");
            const auto variable = std::find(exponents.begin() + stateCount, exponents.begin() + ring.ids.size(), 1);
            row[static_cast<std::size_t>(variable - exponents.begin()) - stateCount] = coefficient;
        }
        return row;
    };
    for (const auto& rate : rates) (void)linearRow(rate);
    std::vector<Polynomial> hyperplanes, basis;
    ExactRows linearForms;
    std::vector<std::size_t> always, basisToHyperplane;
    for (const auto& exponents : terms) {
        auto weight = ring.zero();
        for (std::size_t i = 0; i < rates.size(); ++i) ring.addScaled(weight, rates[i], {}, exponents[i]);
        const auto index = basis.size();
        auto monomial = ring.zero();
        ring.addTerm(monomial, exponents, 1);
        basis.push_back(std::move(monomial));
        if (weight.empty()) {
            always.push_back(index);
            basisToHyperplane.push_back(maxTerms);
            continue;
        }
        if (constantPolynomial(weight)) {
            basisToHyperplane.push_back(maxTerms);
            continue;
        }
        auto normalized = ring.monic(weight);
        const auto same = std::find(hyperplanes.begin(), hyperplanes.end(), normalized);
        basisToHyperplane.push_back(static_cast<std::size_t>(same - hyperplanes.begin()));
        if (same == hyperplanes.end()) {
            linearForms.push_back(linearRow(normalized));
            hyperplanes.push_back(std::move(normalized));
        }
    }
    CaseReport report(ring, request);
    const auto emit = [&](std::span<const std::uint8_t> zero, std::optional<std::size_t> dimension) {
        auto basisRows = always;
        Json conditions = Json::array();
        for (std::size_t i = 0; i < hyperplanes.size(); ++i)
            conditions.push_back(report.condition(zero[i] ? "zero" : "nonzero", hyperplanes[i]));
        for (std::size_t j = 0; j < terms.size(); ++j)
            if (basisToHyperplane[j] < zero.size() && zero[basisToHyperplane[j]]) basisRows.push_back(j);
        std::sort(basisRows.begin(), basisRows.end());
        for (auto& index : basisRows) ++index;
        Json branch{{"conditions", std::move(conditions)},
                    {"summary", "First-integral dimension " + std::to_string(basisRows.size())},
                    {"nullity", basisRows.size()}, {"basis_rows", basisRows}};
        if (dimension) branch["parameter_locus_dimension"] = *dimension;
        report.append(std::move(branch));
    };
    std::vector<std::uint8_t> zero(hyperplanes.size());
    if (point) {
        for (std::size_t i = 0; i < hyperplanes.size(); ++i)
            zero[i] = exactAt(ring, hyperplanes[i], *point, stateCount) == 0;
        emit(zero, {});
    } else {
        // The equalities define an affine subspace over Q. A finite union of
        // proper affine hyperplanes cannot cover its real points. Therefore a
        // branch is nonempty exactly when the equalities are consistent and no
        // excluded equation vanishes identically on that affine subspace.
        const auto search = [&](const auto& recurse, std::size_t index, ExactRows equations,
                                const std::vector<std::size_t>& excluded) -> void {
            ring.context.tick();
            const auto rank = exactKernel(ring, equations, parameterCount).rank;
            if (exactKernel(ring, equations, parameterCount + 1).rank != rank) return;
            for (const auto row : excluded) {
                auto probe = equations;
                probe.push_back(linearForms[row]);
                if (exactKernel(ring, std::move(probe), parameterCount + 1).rank == rank) return;
            }
            if (index == hyperplanes.size()) {
                emit(zero, parameterCount - rank);
                return;
            }
            auto nextExcluded = excluded;
            nextExcluded.push_back(index);
            zero[index] = false;
            recurse(recurse, index + 1, equations, nextExcluded);
            zero[index] = true;
            equations.push_back(linearForms[index]);
            recurse(recurse, index + 1, std::move(equations), excluded);
        };
        search(search, 0, {}, {});
    }
    auto answer = result(ring, basis, "exact_coefficient_classification");
    answer["states"] = states;
    answer["parameters"] = parameters;
    answer["degree"] = limit;
    answer["specialized"] = point.has_value();
    answer["branch_feasibility"] = point ? "exact_at_supplied_point" : "exact_affine_loci";
    answer["search_scope"] =
        "Polynomial first integrals modulo constants, of total degree at most the selected degree, for diagonal fields x_i'=r_i*x_i with affine rational parameter rates. Rows of value are monomials; use each case's one-based basis_rows.";
    return report.finish(std::move(answer));
}


template<class Key>
void addDeterminingCoefficient(Ring& ring, std::map<Key, std::vector<Rational>>& rows, const Key& key,
                               std::size_t column, std::size_t columns, const Rational& contribution) {
    auto row = rows.find(key);
    if (row == rows.end()) {
        if ((rows.size() + 1) * columns > 131072)
            throw Error(7, "The exact determining system exceeds 131072 coefficient entries.");
        row = rows.try_emplace(key, columns, Rational(0)).first;
    }
    auto& entry = row->second[column];
    ring.context.tick();
    entry += contribution;
    checkCoefficient(entry);
}

template<class Key>
ExactRows determiningRows(std::map<Key, std::vector<Rational>> coefficients) {
    ExactRows rows;
    rows.reserve(coefficients.size());
    for (auto& [key, values] : coefficients) {
        (void)key;
        if (std::any_of(values.begin(), values.end(), [](const Rational& x) { return x != 0; }))
            rows.push_back(std::move(values));
    }
    return rows;
}

unsigned maxPolynomialDegree(const Polynomial& p) {
    unsigned highest = 0;
    for (const auto& [exponents, value] : p) {
        (void)value;
        highest = std::max(highest, degree(exponents));
    }
    return highest;
}

Json commutingFields(Ring& ring, const std::vector<Polynomial>& field, unsigned limit) {
    if (field.size() != ring.ids.size() || limit > 3)
        throw Error(1, "commuting_fields needs one rational polynomial per state and degree 0..3.");
    auto terms = ansatz(ring, limit);
    terms.insert(terms.begin(), Monomial{});
    const auto columns = field.size() * terms.size();
    if (columns > 256) throw Error(7, "The commuting-field ansatz exceeds 256 unknown coefficients.");

    // Each column represents a single monomial in one component of G.
    // Its entry at (output component, exponent) is from DG F - DF G.
    using ComponentTerm = std::pair<std::size_t, Monomial>;
    std::map<ComponentTerm, std::vector<Rational>> coefficients;
    for (std::size_t c = 0; c < field.size(); ++c) {
        std::vector<Polynomial> derivatives;
        for (const auto& f : field) derivatives.push_back(ring.derivative(f, c));
        for (std::size_t j = 0; j < terms.size(); ++j) {
            const auto column = c * terms.size() + j;
            auto trial = ring.zero();
            ring.addTerm(trial, terms[j], 1);
            for (const auto& [exponents, coefficient] : lieDerivative(ring, trial, field))
                addDeterminingCoefficient(ring, coefficients, ComponentTerm{c, exponents},
                                          column, columns, coefficient);
            for (std::size_t i = 0; i < field.size(); ++i)
                for (const auto& [exponents, coefficient] : derivatives[i])
                    addDeterminingCoefficient(ring, coefficients, ComponentTerm{i, productMonomial(exponents, terms[j])},
                                              column, columns, -coefficient);
        }
    }
    auto rows = determiningRows(std::move(coefficients));
    const auto equationCount = rows.size();
    auto kernel = exactKernel(ring, std::move(rows), columns);
    const bool nonzeroFlow = std::any_of(field.begin(), field.end(), [](const Polynomial& p) { return !p.empty(); });
    const bool flowRepresentable = nonzeroFlow &&
        std::all_of(field.begin(), field.end(), [&](const Polynomial& p) { return maxPolynomialDegree(p) <= limit; });
    if (flowRepresentable) {
        // RREF kernel columns have an identity block on their free coordinates.
        // Replacing a column by F preserves independence if the matching free
        // coefficient of F is nonzero.
        std::vector<Rational> flow(columns);
        for (std::size_t i = 0; i < field.size(); ++i) {
            for (std::size_t j = 0; j < terms.size(); ++j) {
                const auto found = field[i].find(terms[j]);
                if (found != field[i].end()) flow[i * terms.size() + j] = found->second;
            }
        }
        const auto free = std::find_if(kernel.freeColumns.begin(), kernel.freeColumns.end(),
                                       [&](std::size_t column) { return flow[column] != 0; });
        if (free == kernel.freeColumns.end()) throw Error(4, "Could not recover the known commuting flow.");
        const auto replace = kernel.basis.begin() + (free - kernel.freeColumns.begin());
        *replace = std::move(flow);
        std::iter_swap(kernel.basis.begin(), replace);
    }
    std::vector<std::vector<Polynomial>> fields;
    for (const auto& basis : kernel.basis) {
        std::vector<Polynomial> candidate(field.size(), ring.zero());
        for (std::size_t i = 0; i < field.size(); ++i)
            for (std::size_t j = 0; j < terms.size(); ++j)
                ring.addTerm(candidate[i], terms[j], basis[i * terms.size() + j]);
        for (std::size_t i = 0; i < field.size(); ++i) {
            auto residual = lieDerivative(ring, candidate[i], field);
            ring.addScaled(residual, lieDerivative(ring, field[i], candidate), {}, -1);
            if (!residual.empty()) throw Error(4, "Internal exact commutator verification failed.");
        }
        fields.push_back(std::move(candidate));
    }
    std::vector<Polynomial> entries;
    for (std::size_t component = 0; component < field.size(); ++component)
        for (auto& candidate : fields) entries.push_back(std::move(candidate[component]));
    auto answer = result(ring, entries, "exact_residual_verified");
    answer["rows"] = field.size();
    answer["columns"] = fields.size();
    answer["degree"] = limit;
    answer["equations"] = equationCount;
    answer["ansatz_size"] = columns;
    answer["rank"] = kernel.rank;
    answer["nullity"] = fields.size();
    answer["flow_basis_column"] = flowRepresentable ? Json(1) : Json();
    answer["additional_dimension"] = fields.size() - (flowRepresentable ? 1 : 0);
    answer["evidence"] = "exact_identity_checked";
    answer["search_scope"] =
        "Rational polynomial fields G of bounded total degree with DG*F-DF*G=0. Columns are basis fields. Additional fields are linearly independent over Q; pointwise independence is a separate condition.";
    if (fields.empty()) answer["text"] = "No nonzero commuting fields in the declared degree bound.";
    return answer;
}

std::vector<Polynomial> darbouxFamily(Ring& ring, const std::vector<Polynomial>& field,
                                     const Polynomial& cofactor, unsigned limit, bool includeConstants = false) {
    auto terms = ansatz(ring, limit);
    if (includeConstants || !cofactor.empty()) terms.insert(terms.begin(), Monomial{});
    std::map<Monomial, std::vector<Rational>> coefficients;
    for (std::size_t j = 0; j < terms.size(); ++j) {
        auto trial = ring.zero();
        ring.addTerm(trial, terms[j], 1);
        auto residual = lieDerivative(ring, trial, field);
        ring.addScaled(residual, cofactor, terms[j], -1);
        for (const auto& [exponents, coefficient] : residual)
            addDeterminingCoefficient(ring, coefficients, exponents, j, terms.size(), coefficient);
    }
    auto kernel = exactKernel(ring, determiningRows(std::move(coefficients)), terms.size());
    std::vector<Polynomial> family;
    for (const auto& basis : kernel.basis) {
        auto f = ring.zero();
        for (std::size_t i = 0; i < terms.size(); ++i) ring.addTerm(f, terms[i], basis[i]);
        auto residual = lieDerivative(ring, f, field);
        ring.addScaled(residual, ring.multiply(cofactor, f), {}, -1);
        if (f.empty() || (!includeConstants && constantPolynomial(f)) || !residual.empty())
            throw Error(4, "Internal exact Darboux verification failed.");
        family.push_back(std::move(f));
    }
    return family;
}

Json darbouxSearch(Ring& ring, const Json& request) {
    const auto field = ring.polynomials(request.at("entries"));
    const auto limit = request.value("degree", 1u);
    if (field.size() != ring.ids.size() || limit < 1 || limit > 4)
        throw Error(1, "darboux_search needs one exact rational polynomial per state and degree 1..4.");
    const bool fixedScope = request.contains("rhs");
    std::vector<Polynomial> cofactors;
    const auto record = [&](Polynomial cofactor) {
        if (std::find(cofactors.begin(), cofactors.end(), cofactor) == cofactors.end())
            cofactors.push_back(std::move(cofactor));
    };
    if (fixedScope) {
        const auto candidates = ring.polynomials(request.at("rhs"));
        if (candidates.empty()) throw Error(1, "Supply at least one cofactor, or omit rhs to probe automatically.");
        for (const auto& cofactor : candidates) record(cofactor);
    } else {
        record(ring.zero());
        for (std::size_t coordinate = 0; coordinate < field.size(); ++coordinate) {
            Monomial exponents{};
            exponents[coordinate] = 1;
            auto divisor = ring.zero();
            ring.addTerm(divisor, exponents, 1);
            auto division = ring.divide(field[coordinate], {divisor});
            if (division.remainder.empty()) record(std::move(division.quotients.front()));
        }
    }
    Json families = Json::array();
    Json ratios = Json::array();
    std::vector<Polynomial> entries;
    for (const auto& cofactor : cofactors) {
        const auto family = darbouxFamily(ring, field, cofactor, limit);
        std::vector<std::size_t> indices;
        for (const auto& candidate : family) {
            indices.push_back(entries.size() / 2 + 1);
            entries.push_back(candidate);
            entries.push_back(cofactor);
        }
        families.push_back({{"cofactor", ring.source(cofactor)}, {"basis_rows", std::move(indices)},
                            {"dimension_modulo_constants", family.size()}, {"zero_cofactor", cofactor.empty()}});
        if (family.size() < 2) continue;
        // Distinct basis elements are linearly independent, so this ratio
        // remains nonconstant after cancelling common factors. The original
        // denominator exclusion still applies on the trajectory domain.
        const auto& numerator = family.front();
        const auto& denominator = family.back();
        auto residual = ring.multiply(denominator, lieDerivative(ring, numerator, field));
        ring.addScaled(residual, ring.multiply(numerator, lieDerivative(ring, denominator, field)), {}, -1);
        if (denominator.empty() || !residual.empty()) throw Error(4, "Internal exact first-integral ratio verification failed.");
        ratios.push_back({
            {"numerator", ring.source(numerator)}, {"denominator", ring.source(denominator)},
            {"conditions", Json::array({{{"relation", "nonzero"}, {"expression", ring.source(denominator)}}})},
            {"verified", true}});
    }
    auto answer = result(ring, entries, "exact_residual_verified",
                         fixedScope ? "complete_within_stated_domain_or_search_class" : "partial");
    answer["rows"] = entries.size() / 2;
    answer["columns"] = 2;
    answer["degree"] = limit;
    answer["families"] = std::move(families);
    answer["rational_integrals"] = std::move(ratios);
    answer["evidence"] = "exact_identity_checked";
    answer["search_scope"] = fixedScope ?
        "All bounded-degree rational polynomial families for the explicitly supplied cofactors. The zero-cofactor family is reported modulo constants." :
        "All bounded-degree rational polynomial families for zero and any distinct polynomial quotients F_i/x_i found by coordinate probes. Other cofactors have not been searched. The zero-cofactor family is reported modulo constants.";
    if (entries.empty()) answer["text"] = "No nonconstant Darboux polynomials for the tested cofactors within the degree bound.";
    return answer;
}

#include "symbolic_affine_flow.inc"
#include "symbolic_affine_restriction.inc"
#include "symbolic_flow_search.inc"

#include "symbolic_auxiliary_trajectory.inc"
#include "symbolic_rational_ansatz_matching.inc"

#include "symbolic_word_dependencies.inc"

using Sturm = std::vector<Polynomial>;

Rational atPoint(Ring& ring, const Polynomial& polynomial, const Rational& x) {
    if (polynomial.empty()) return 0;
    auto term = polynomial.rbegin();
    auto previousDegree = degree(term->first);
    Rational value = term->second;
    for (++term; term != polynomial.rend(); ++term) {
        const auto nextDegree = degree(term->first);
        value *= scalarPower(ring, x, previousDegree - nextDegree);
        value += term->second;
        checkCoefficient(value);
        previousDegree = nextDegree;
    }
    value *= scalarPower(ring, x, previousDegree);
    checkCoefficient(value);
    return value;
}

Sturm sturmSequence(Ring& ring, const Polynomial& squarefree) {
    auto derivative = ring.derivative(squarefree, 0);
    Sturm sequence{squarefree};
    while (!derivative.empty()) {
        auto remainder = ring.divide(sequence.back(), {derivative}).remainder;
        auto next = ring.zero();
        // Sign-preserving normalization controls coefficient growth while
        // leaving the Sturm variations unchanged.
        if (!remainder.empty())
            ring.addScaled(next, remainder, {}, -Rational(1) / abs(remainder.rbegin()->second));
        sequence.push_back(std::move(derivative));
        derivative = std::move(next);
    }
    return sequence;
}

std::size_t variations(Ring& ring, const Sturm& sequence, const Rational& x) {
    std::size_t count = 0;
    int previous = 0;
    for (const auto& polynomial : sequence) {
        ring.context.tick();
        const auto value = atPoint(ring, polynomial, x);
        const int sign = value > 0 ? 1 : value < 0 ? -1 : 0;
        if (sign == 0) continue;
        if (previous != 0 && previous != sign) ++count;
        previous = sign;
    }
    return count;
}

#include "symbolic_improper_quadrature.inc"
#include "symbolic_weighted_improper_quadrature.inc"
#include "symbolic_exponential_improper_quadrature.inc"
#include "symbolic_assumption_feasibility.inc"
#include "symbolic_quadratic_root_partition.inc"
#include "symbolic_algebra_property_family.inc"

Json isolateReal(Ring& ring, const Polynomial& input, unsigned bits, unsigned bitLimit = 40) {
    if (input.empty())
        throw Error(1, "The zero polynomial vanishes on the whole real line.");
    const auto d = degree(input.rbegin()->first);
    if (d > 32 || bits < 1 || bits > bitLimit)
        throw Error(1, "Native Sturm isolation supports degree at most 32 and interval precision 1.." + std::to_string(bitLimit) + " bits.");
    const auto monic = ring.monic(input);
    const auto squarefree = ring.exactQuotient(monic, ring.gcd(monic, ring.derivative(monic, 0)));
    const auto sturm = sturmSequence(ring, squarefree);
    const auto factorization = squareFree(ring, monic);
    std::vector<Sturm> factorSequences;
    for (const auto& factor : factorization.at("entries"))
        factorSequences.push_back(sturmSequence(ring, ring.polynomial(factor)));
    Rational largest = 0;
    for (const auto& [term, coefficient] : squarefree)
        if (term != squarefree.rbegin()->first && abs(coefficient) > largest) largest = abs(coefficient);
    const Rational bound = largest + 2;
    const Rational width = Rational(1) / (Integer(1) << bits);
    struct Interval {
        Rational left;
        Rational right;
        std::size_t leftVariations;
        std::size_t rightVariations;
    };
    const auto high = variations(ring, sturm, -bound);
    const auto low = variations(ring, sturm, bound);
    if (high < low || high - low > d)
        throw Error(4, "The Sturm sequence failed its root count bound.");
    std::vector<Interval> pending{{-bound, bound, high, low}};
    Json roots = Json::array();
    while (!pending.empty()) {
        ring.context.tick();
        auto interval = std::move(pending.back());
        pending.pop_back();
        const auto count = interval.leftVariations - interval.rightVariations;
        if (count == 0) continue;
        const auto span = Rational(interval.right - interval.left);
        if (count == 1 && span <= width) {
            std::size_t found = factorSequences.size();
            for (std::size_t i = 0; i < factorSequences.size(); ++i) {
                if (variations(ring, factorSequences[i], interval.left) ==
                    variations(ring, factorSequences[i], interval.right)) continue;
                if (found != factorSequences.size())
                    throw Error(4, "An isolated root belongs to more than one square-free factor.");
                found = i;
            }
            if (found == factorSequences.size()) throw Error(4, "No square-free factor contains the isolated root.");
            roots.push_back({{"kind", "real_algebraic_root"},
                             {"polynomial", ring.graph(factorization.at("entries").at(found))},
                             {"polynomial_source", factorization.at("entries").at(found)},
                             {"left", interval.left.str()}, {"right", interval.right.str()},
                             {"multiplicity", factorization.at("multiplicities").at(found)},
                             {"index", roots.size() + 1}});
            continue;
        }
        Rational middle = (interval.left + interval.right) / 2;
        // Pick a nonroot split. If the midpoint is a root, among degree+1
        // distinct rational alternatives in the middle third some cannot be.
        for (unsigned i = 0; atPoint(ring, squarefree, middle) == 0; ++i) {
            if (i > d) throw Error(4, "Unable to find a nonroot Sturm split.");
            middle = interval.left + span * Rational(d + 2 + i) / (3 * (d + 2));
            checkCoefficient(middle);
        }
        const auto center = variations(ring, sturm, middle);
        if (center > interval.leftVariations || center < interval.rightVariations)
            throw Error(4, "The Sturm split failed exact variation monotonicity.");
        pending.push_back({middle, interval.right, center, interval.rightVariations});
        pending.push_back({interval.left, std::move(middle), interval.leftVariations, center});
    }
    if (roots.size() != high - low) throw Error(4, "Sturm isolation did not cover the root count.");
    auto value = result(ring, {}, "algebraic_certificate_verified");
    std::string text;
    for (const auto& root : roots) {
        if (!text.empty()) text += '\n';
        text += "Root " + std::to_string(root.at("index").get<std::size_t>()) + " in (" +
                root.at("left").get<std::string>() + ", " + root.at("right").get<std::string>() +
                "), multiplicity " + std::to_string(root.at("multiplicity").get<unsigned>());
    }
    value["text"] = text.empty() ? "No real roots." : text;
    value["value"] = {{"kind", "list"}, {"items", roots}};
    value["root_intervals"] = std::move(roots);
    value["real_root_count"] = high - low;
    value["bits"] = bits;
    value["defining_polynomial"] = ring.source(input);
    value["root_domain"] = "real";
    value["method"] = "exact rational Sturm counts on open isolating intervals; each interval contains one distinct root";
    return value;
}

#include "symbolic_certified_delay_events.inc"
#include "symbolic_polynomial_delay_witness.inc"
#include "symbolic_planar_darboux.inc"
#include "symbolic_fuchsian_monodromy.inc"
#include "symbolic_planar_multipliers.inc"
#include "symbolic_global_radial_orbits.inc"

Json polynomialInfo(Ring& ring, const std::vector<Polynomial>& polynomials) {
    auto value = result(ring, polynomials);
    Json information = Json::array();
    for (const auto& polynomial : polynomials) {
        Json terms = Json::array();
        unsigned total = 0;
        std::vector<unsigned> coordinateDegrees(ring.ids.size(), 0);
        for (auto at = polynomial.rbegin(); at != polynomial.rend(); ++at) {
            ring.context.tick();
            const auto& [monomial, coefficient] = *at;
            total = std::max(total, degree(monomial));
            std::vector<unsigned> exponents;
            for (std::size_t i = 0; i < ring.ids.size(); ++i) {
                coordinateDegrees[i] = std::max(coordinateDegrees[i], static_cast<unsigned>(monomial[i]));
                exponents.push_back(monomial[i]);
            }
            terms.push_back({{"coefficient", coefficient.str()}, {"exponents", std::move(exponents)}});
        }
        Json leading = terms.empty() ? Json(nullptr) : terms.front();
        information.push_back({{"terms", std::move(terms)}, {"leading_term", std::move(leading)},
                               {"total_degree", polynomial.empty() ? Json(nullptr) : Json(total)},
                               {"coordinate_degrees", polynomial.empty() ? Json(nullptr) : Json(coordinateDegrees)}});
    }
    value["polynomials"] = std::move(information);
    return value;
}

Json rationalNormalize(Ring& ring, const Json& expression) {
    auto original = ring.fraction(ring.graph(expression));
    if (original.denominator.empty()) throw Error(2, "A rational function has a zero denominator.");
    // Record the original denominator before cancellation. The enclosing scalar
    // context also preserves exclusions found while parsing all source nodes.
    ring.context.condition("nonzero", ring.expression(original.denominator));
    const auto common = ring.gcd(original.numerator, original.denominator);
    const auto partialTop = ring.exactQuotient(original.numerator, common);
    const auto partialBottom = ring.exactQuotient(original.denominator, common);
    const Rational scale = Rational(1) / partialBottom.rbegin()->second;
    auto top = ring.zero(), bottom = ring.zero();
    ring.addScaled(top, partialTop, {}, scale);
    ring.addScaled(bottom, partialBottom, {}, scale);
    if (ring.multiply(original.numerator, bottom) != ring.multiply(top, original.denominator))
        throw Error(4, "Rational normalization failed exact cross multiplication.");
    auto numerator = ring.expression(top);
    auto denominator = ring.expression(bottom);
    auto value = status("algebraic_certificate_verified", "complete_within_stated_domain_or_search_class");
    value["entries"] = {ring.context.source(ring.context.div(numerator, denominator))};
    value["rows"] = 1;
    value["columns"] = 1;
    value["variables"] = ring.ids;
    value["numerator"] = ring.context.source(numerator);
    value["denominator"] = ring.context.source(denominator);
    value["cancelled_factor"] = ring.source(common);
    return value;
}

#include "symbolic_rational_field.inc"
#include "symbolic_parameter_matrix_cases.inc"
#include "symbolic_affine_sdp_line.inc"
#include "symbolic_quartic_sos.inc"
#include "symbolic_conic_certificate_search.inc"
#include "symbolic_dynamics_sos_search.inc"
#include "symbolic_planar_hopf_certificate.inc"
#include "symbolic_metric_geometry.inc"
#include "symbolic_lie_symmetry.inc"
#include "symbolic_poisson_structure.inc"
#include "symbolic_surface_geometry.inc"
#include "symbolic_curve_geometry.inc"
#include "symbolic_geodesic_field.inc"
#include "symbolic_rational_connection.inc"
#include "symbolic_affine_connection.inc"
#include "symbolic_differential_operator.inc"
#include "symbolic_series_recurrence.inc"
#include "symbolic_ideal_syzygies.inc"
#include "symbolic_variational_jets.inc"
#include "symbolic_differential_closure.inc"
#include "symbolic_differential_elimination.inc"
#include "symbolic_trajectory_identifiability.inc"
#include "symbolic_differential_identifiability.inc"
#include "symbolic_polynomial_factorization.inc"
#include "symbolic_poisson_synthesis.inc"
#include "symbolic_operator_factorization.inc"
#include "symbolic_rational_operator.inc"
#include "symbolic_differential_flow_search.inc"
#include "symbolic_bivariate_feasibility.inc"
#include "symbolic_affine_linear_orbits.inc"
#include "symbolic_neutral_delay_bounds.inc"
#include "symbolic_univariate_primary.inc"
#include "symbolic_ramified_series.inc"
#include "symbolic_shape_position.inc"
#include "symbolic_shape_primary_decomposition.inc"
#include "symbolic_zero_dimensional_radical.inc"
#include "symbolic_ideal_decomposition.inc"
#include "symbolic_differential_decomposition.inc"
#include "symbolic_differential_characteristic.inc"
#include "symbolic_dae_decomposition.inc"
#include "symbolic_regular_chains.inc"
#include "symbolic_differential_jet_fiber.inc"
#include "symbolic_finite_shapley.inc"
#include "symbolic_gaussian_polynomial_shapley.inc"
#include "symbolic_student_t_shapley.inc"
#include "symbolic_rational_scale_boxes.inc"
#include "symbolic_polynomial_density_shapley.inc"
#include "symbolic_modular_ideal.inc"
#include "symbolic_polynomial_connections.inc"
#include "symbolic_generalized_hopf.inc"
#include "symbolic_focus_bifurcation.inc"
#include "symbolic_double_hopf.inc"
#include "symbolic_directional_escape.inc"

Json groebnerReport(Ring& ring, Groebner basis, std::size_t eliminate) {
    const auto remains = [eliminate](const Polynomial& polynomial) {
        return std::none_of(polynomial.begin(), polynomial.end(), [eliminate](const auto& term) {
            return std::any_of(term.first.begin(), term.first.begin() + static_cast<std::ptrdiff_t>(eliminate),
                               [](unsigned power) { return power != 0; });
        });
    };
    std::vector<Polynomial> entries;
    Json certificates = Json::array();
    for (std::size_t i = 0; i < basis.generators.size(); ++i) {
        ring.context.tick(basis.generators[i].size());
        if (!remains(basis.generators[i])) continue;
        entries.push_back(std::move(basis.generators[i]));
        certificates.push_back(ring.sources(basis.certificates[i]));
    }
    auto value = result(ring, entries, "algebraic_certificate_verified");
    value["membership_certificates"] = std::move(certificates);
    value["is_reduced_basis"] = false;
    value["eliminated_variables"] = std::vector<std::string>(ring.ids.begin(), ring.ids.begin() + static_cast<std::ptrdiff_t>(eliminate));
    if (eliminate != 0)
        value["projection_scope"] = "Generators of the elimination ideal (algebraic closure information); attainable projected points and real feasibility are not classified.";
    return value;
}

#include "symbolic_differential_jet_ring.inc"
#include "symbolic_dae_analytic_lift.inc"
#include "symbolic_coupled_differential_characteristic.inc"
Json verifyCandidate(Ring& ring, std::string_view action, const std::vector<Polynomial>& field,
                     const std::vector<Polynomial>& supplied) {
    if (field.size() != ring.ids.size() || supplied.size() != 2)
        throw Error(1, "Supply one component per state and a pair in rhs.");
    const auto& first = supplied[0];
    const auto& second = supplied[1];
    auto residual = ring.zero();
    if (action == "verify_darboux") {
        if (first.empty() || std::none_of(first.begin(), first.end(), [](const auto& term) {
                return degree(term.first) > 0;
            }))
            throw Error(1, "Darboux verification requires a nonconstant candidate.");
        residual = lieDerivative(ring, first, field);
        ring.addScaled(residual, ring.multiply(first, second), {}, -1);
    } else {
        if (second.empty()) throw Error(2, "The first-integral denominator cannot be the zero polynomial.");
        ring.context.condition("nonzero", ring.expression(second));
        residual = ring.multiply(second, lieDerivative(ring, first, field));
        ring.addScaled(residual, ring.multiply(first, lieDerivative(ring, second, field)), {}, -1);
    }
    const bool verified = residual.empty();
    auto value = result(ring, {residual}, verified ? "exact_residual_verified" : "failed_verification", "one_candidate");
    value["verified"] = verified;
    value["verification_scope"] = action == "verify_darboux"
        ? "The returned residual is df[F] - K f for the supplied nonconstant polynomial f and cofactor K."
        : "The returned residual is D dN[F] - N dD[F] on the domain D != 0.";
    value["candidate"] = ring.source(first);
    value[action == "verify_darboux" ? "cofactor" : "denominator"] = ring.source(second);
    return value;
}

Json verifyInvariantIdeal(Ring& ring, const std::vector<Polynomial>& field,
                          const std::vector<Polynomial>& relations) {
    if (field.size() != ring.ids.size() || relations.empty())
        throw Error(1, "Supply one component per state and at least one constraint in rhs.");
    const auto basis = groebner(ring, relations);
    std::vector<Polynomial> residuals;
    Json certificates = Json::array();
    for (const auto& relation : relations) {
        const auto derivative = lieDerivative(ring, relation, field);
        auto division = ring.divide(derivative, basis.generators);
        std::vector<Polynomial> quotient(relations.size(), ring.zero());
        for (std::size_t j = 0; j < basis.generators.size(); ++j)
            for (std::size_t i = 0; i < relations.size(); ++i)
                ring.addScaled(quotient[i], ring.multiply(basis.certificates[j][i], division.quotients[j]), {}, 1);
        verifyCombination(ring, derivative, division.remainder, relations, quotient);
        certificates.push_back(ring.sources(quotient));
        residuals.push_back(std::move(division.remainder));
    }
    const bool invariant = std::all_of(residuals.begin(), residuals.end(),
                                       [](const auto& residual) { return residual.empty(); });
    auto value = result(ring, residuals, invariant ? "algebraic_certificate_verified" : "unknown",
                        invariant ? "complete_within_stated_domain_or_search_class" : "unresolved_cases_remain");
    value["ideal_preserved"] = invariant;
    value["constraints"] = ring.sources(relations);
    value["membership_certificates"] = std::move(certificates);
    value["verification_scope"] = invariant
        ? "Each Lie derivative is in the original constraint ideal. Its zero set is invariant on the existence interval of the polynomial flow."
        : "At least one Lie derivative is outside the stated ideal. This ideal-preservation certificate does not establish invariance of its zero set.";
    return value;
}

Json idealReduce(Ring& ring, const Polynomial& input, const std::vector<Polynomial>& relations) {
    auto basis = groebner(ring, relations);
    auto division = ring.divide(input, basis.generators);
    std::vector<Polynomial> certificate(relations.size(), ring.zero());
    for (std::size_t j = 0; j < basis.generators.size(); ++j) {
        for (std::size_t i = 0; i < relations.size(); ++i) {
            auto product = ring.multiply(basis.certificates[j][i], division.quotients[j]);
            ring.addScaled(certificate[i], product, {}, 1);
        }
    }
    verifyCombination(ring, input, division.remainder, relations, certificate);
    auto answer = result(ring, {division.remainder}, "algebraic_certificate_verified");
    answer["member"] = division.remainder.empty();
    answer["quotients"] = ring.sources(certificate);
    answer["certificate_scope"] = "Input equals normal form plus the sum of each quotient times its corresponding original generator.";
    return answer;
}
}

bool proveAnalyticRationalZero(ScalarContext& context, const Expr& input) {
    if (context.complex() || context.approximate() || !context.exact(input)) return false;
    try {
        return analyticRationalZero(context, input);
    } catch (const Error& error) {
        if (error.status == 1) return false;
        throw;
    }
}

std::optional<nlohmann::json> executePolynomials(ScalarContext& context, const nlohmann::json& request,
                                                 std::string_view action) {
    if(action=="classify_radial_orbits")return global_radial_orbits::classify(context,request);
    if(action=="classify_affine_linear_orbits")return affine_linear_orbits::classify(context,request);
    if(action=="certify_exponential_integral") {
        Ring ring(context,request);
        return exponential_quadrature::integrate(ring,request);
    }
    if(action=="certify_weighted_improper_integral") {
        Ring ring(context,request);
        return weighted_quadrature::integrate(ring,request);
    }
    if(action=="certify_improper_integral") {
        Ring ring(context,request);
        return improper_quadrature::integrate(ring,request);
    }
    if(action=="regular_chains") {
        Ring ring(context,request);
        return regular_chains::compute(ring,request);
    }
    if(action=="ideal_decompose") {
        Ring ring(context,request);
        return ideal_decomposition::compute(ring,request);
    }
    if(action=="certify_rational_dimension_scales"||action=="shapley_polynomial_density") {
        Ring ring(context,request);
        return action=="shapley_polynomial_density"?polynomial_density_shapley::solve(ring,request):rational_scale_boxes::solve(ring,request);
    }
    if(action=="shapley_finite")return finite_shapley::compute(context,request);
    if(action=="shapley_gaussian_polynomial") {
        Ring ring(context,request);
        return gaussian_polynomial_shapley::compute(ring,request);
    }
    if(action=="shapley_student_t") {
        Ring ring(context,request);
        return student_t_shapley::compute(ring,request);
    }
    if(action=="zero_dimensional_radical") {
        Ring ring(context,request);
        return zero_dimensional_radical::compute(ring,request);
    }
    if(action=="shape_primary_decomposition") {
        Ring ring(context,request);
        return shape_primary_decomposition::compute(ring,request);
    }
    if(action=="shape_position") {
        Ring ring(context,request);
        return shape_position::compute(ring,request);
    }
    if(action=="principal_primary") {
        Ring ring(context,request);
        return principalPrimary(ring,request);
    }
    if(action=="primary_univariate") {
        Ring ring(context,request);
        return univariate_primary::compute(ring,request);
    }
    if(action=="variational_jets") {
        Ring ring(context,request);
        return variational_jets::compute(ring,request);
    }
    if(action=="ideal_syzygies") {
        Ring ring(context,request);
        return ideal_syzygies::compute(ring,request);
    }
    if(action=="reconstruct_recurrence"||action=="operator_series_recurrence") {
        Ring ring(context,request);
        return action=="reconstruct_recurrence"?series_recurrence::reconstruct(ring,request):
            series_recurrence::fromOperator(ring,request);
    }
    if(action=="ramified_series") {
        Ring ring(context,request);
        return ramified_series::compute(ring,request);
    }
    if(action=="operator_adjoint") {
        Ring ring(context,request);
        return differential_operator::adjoint(ring,request);
    }
    if(action=="operator_transform") {
        Ring ring(context,request);
        return differential_closure::transform(ring,request);
    }
    if(action=="operator_factor") {
        Ring ring(context,request);
        if(request.value("coefficient_field",std::string{})=="rational"||request.contains("search"))
            return rational_operator::factor(ring,request);
        return operator_factorization::compute(ring,request);
    }
    if(action=="operator_closure") {
        Ring ring(context,request);
        const auto mode=request.value("closure",std::string{});
        if(mode=="greatest_common_right_divisor")return rational_operator::commonRightDivisor(ring,request);
        if(mode=="common_left_multiple") {
            if(ring.ids.size()!=1)throw Error(1,"A common left multiple requires one declared real coordinate.");
            const auto left=differential_operator::readOperator(ring,request.at("entries"));
            const auto right=differential_operator::readOperator(ring,request.at("right"));
            differential_operator::requireExact(ring);
            return operator_factorization::commonLeftMultiple(ring,left,right);
        }
        return differential_closure::compute(ring,request);
    }
    if(action=="operator_compose"||action=="operator_apply") {
        Ring ring(context,request);
        return differential_operator::compute(ring,request,action=="operator_compose");
    }
    if(action=="differential_normal_form")
        return differential_jet_ring::normalForm(context,request);
    if(action=="dae_analytic_lift")
        return dae_analytic_lift::compute(context,request);
    if(action=="dae_jet_decompose")
        return differential_jet_ring::daeDecompose(context,request);
    if(action=="discover_invariant_branches")
        return differential_jet_ring::discover(context,request);
    if(action=="differential_characteristic_decompose") {
        if(request.value("jet_columns",1u)>1&&request.value("jet_rows",1u)>1)
            return coupled_differential_characteristic::compute(context,request);
        return differential_characteristic::compute(context,request);
    }
    if(action=="differential_decompose")
        return differential_decomposition::compute(context,request);
    if(action=="dae_decompose")
        return dae_decomposition::compute(context,request);
    if(action=="differential_jet_fiber")
        return differential_jet_fiber::compute(context,request);
    if(action=="verify_lie_symmetry")return lie_symmetry::verify(context,request);
    if(action=="discover_rational_integrals"||action=="restrict_polynomial_flow") {
        Ring ring(context,request);
        return action=="discover_rational_integrals"?differential_flow_search::rationalIntegrals(ring,request):
            differential_flow_search::polynomialFlow(ring,request);
    }
    if(action=="integrability_test") {
        Ring ring(context,request);
        return differential_flow_search::integrability(ring,request);
    }
    if(action=="search_time_symmetries"||action=="reduce_integral_level") {
        Ring ring(context,request);
        return action=="search_time_symmetries"?differential_flow_search::timeSymmetries(ring,request):
            differential_flow_search::integralLevel(ring,request);
    }
    if(action=="restrict_affine_flow")return affine_restriction::reduce(context,request);
    if(action=="differential_eliminate")
        return differential_elimination::eliminate(context,request);
    if(action=="trajectory_identifiability")
        return trajectory_identifiability::analyze(context,request);
    if(action=="constrained_output_eliminate")
        return trajectory_identifiability::eliminate(context,request);
    if(action=="differential_identifiability")
        return differential_identifiability::analyze(context,request);
    if(action=="ode_taylor") {
        Ring ring(context,request);
        return ode_taylor::compute(ring,request);
    }
    if (action=="modular_groebner"||action=="modular_normal_form"||
        action=="modular_eliminate"||action=="modular_saturate"||action=="modular_primary_decompose") {
        Ring ring(context,request);
        return modular_ideal::execute(ring,request,action);
    }
    if(action=="exclude_periodic_lyapunov") {
        Ring ring(context,request);
        return periodic_lyapunov::execute(ring,request);
    }
    if(action=="verify_regional_lyapunov") {
        Ring ring(context,request);
        return regional_lyapunov::verify(ring,request);
    }
    if(action=="search_diagonal_lyapunov") {
        Ring ring(context,request);
        return regional_lyapunov::search(ring,request);
    }
    if(action=="ito_transform") {
        Ring ring(context,request);
        return itoCoordinateTransform(ring,request);
    }
    if(action=="nondimensional_ode") {
        Ring ring(context,request);
        return nondimensionalOde(ring,request);
    }
    if(action=="observable_ode") {
        Ring ring(context,request);
        return observableEquation(ring,request);
    }
    if (action == "certify_neutral_delay"||action == "certify_retarded_delay")
        return neutral_delay_bounds::certify(context,request,action == "certify_retarded_delay");
    if (action == "certified_polynomial_delay_events")
        return certified_polynomial_delay::verify(context,request);
    if (action == "certified_delay_events") {
        Ring ring(context,request);
        return certified_delay_events::compute(ring,request);
    }
    if(action=="quadratic_root_partition"||action=="cubic_root_partition") {
        Ring ring(context,request);
        return root_partition::run(ring,request,action=="cubic_root_partition");
    }
    if (action == "symbolic_algebra_property_family") return algebra_property_family::condition(context, request);
    if(action=="certify_planar_hopf") {
        Ring ring(context,request);
        return planar_hopf::certify(ring,request);
    }
    if(action=="search_dynamics_sos") {
        Ring ring(context,request);
        return dynamics_sos::solve(ring,request);
    }
    if(action=="search_affine_sdp"||action=="search_sos") {
        Ring ring(context,request);
        return action=="search_sos"?conic_search::solveSos(ring,request):conic_search::solveSdp(ring,request);
    }
    if(action=="quartic_sos") {
        Ring ring(context,request);
        return quartic_sos::solve(ring,request);
    }
    if(action=="affine_sdp_line") {
        Ring ring(context,request);
        return affine_sdp_line::solve(ring,request);
    }
    if (action == "poisson_synthesize") {
        Ring ring(context,request);
        return poisson_synthesis::compute(ring,request);
    }
    if (action == "poisson_structure") {
        Ring ring(context,request);
        return poisson_structure::compute(ring,request);
    }
    if (action == "verify_rational_connection") return rational_connection::verify(context,request);
    if (action == "certify_affine_connection") return affine_connection::certify(context,request);
    if(action=="discover_polynomial_connections"||action=="certify_generalized_hopf"||action=="certify_double_hopf"||
       action=="certify_directional_escape") {
        Ring ring(context,request);
        if(action=="discover_polynomial_connections")return polynomial_connections::compute(ring,request);
        if(action=="certify_double_hopf")return double_hopf::certify(ring,request);
        if(action=="certify_generalized_hopf") {
            if(request.value("mode",std::string("radial"))=="focus")return focus_bifurcation::certify(ring,request);
            return generalized_hopf::certify(ring,request);
        }
        return directional_escape::certify(ring,request);
    }
    if (action == "curve_geometry") {
        Ring ring(context,request);
        return curve_geometry::compute(ring,request);
    }
    if (action == "surface_geometry") {
        Ring ring(context,request);
        return surface_geometry::compute(ring,request);
    }
    if (action == "geodesic_field") return geodesic_field::compute(context,request);
    if (action == "metric_geometry") {
        Ring ring(context,request);
        return metric_geometry::compute(ring,request);
    }
    if (action == "fuchsian_matrix_monodromy") {
        Ring ring(context, {{"variables", {"penta_monodromy_coordinate"}}});
        return fuchsian_monodromy::matrixMonodromy(ring, request);
    }
    if (action == "fuchsian_monodromy") {
        Ring ring(context, {{"variables", {"penta_monodromy_coordinate"}}});
        return fuchsian_monodromy::compute(ring, request);
    }
    if (action == "match_rational_ansatz") {
        Ring ring(context, request);
        return rational_ansatz_matching::compute(ring, request);
    }
    if (action == "symbolic_condition_feasibility") {
        if (context.complex() || context.approximate())
            return feasibility::unknown("Feasibility requires exact real inputs.");
        return feasibility::assess(context, request);
    }
    if (action == "integrating_factors" || action == "inverse_jacobi_multipliers") {
        Ring ring(context, request);
        return planar_multipliers::compute(ring, request, action == "inverse_jacobi_multipliers");
    }
    static constexpr std::array<std::string_view, 31> operations{
        "rational_field", "rational_matrix",
        "polynomial_info", "polynomial_divide", "polynomial_gcd", "polynomial_lcm", "polynomial_squarefree", "polynomial_factor",
        "polynomial_resultant", "polynomial_discriminant", "rational_normalize", "groebner",
        "ideal_reduce", "ideal_saturate", "first_integrals", "polynomial_isolate_real",
        "verify_darboux", "verify_rational_integral", "verify_invariant_ideal",
        "linear_cases", "quadratic_cases", "diagonal_first_integral_cases", "commuting_fields", "darboux_search", "planar_darboux_lines", "verify_affine_flow", "verify_auxiliary_trajectory", "word_dependencies", "search_flow_equivalence", "linear_system_cases", "rational_system_cases"};
    if (std::find(operations.begin(), operations.end(), action) == operations.end()) return {};
    Ring ring(context, request);
    const auto& entries = request.at("entries");
    const auto requireCount = [&](std::size_t count) {
        if (!entries.is_array() || entries.size() != count)
            throw Error(1, "Wrong number of inputs for " + std::string(action) + ".");
    };
    const auto requireUnivariate = [&] {
        if (ring.ids.size() != 1) throw Error(1, "This native rational operation requires one indeterminate.");
    };
    const auto labelOrder = [&](Json value) {
        value["order"] = request.value("order", std::string("lex"));
        return value;
    };
    if (action == "rational_field") return labelOrder(rationalField(ring, request));
    if (action == "rational_matrix") return labelOrder(rationalFieldMatrix(ring, request));
    if (action == "rational_normalize") {
        requireCount(1);
        requireUnivariate();
        return labelOrder(rationalNormalize(ring, entries.at(0)));
    }
    if (action == "polynomial_info") return labelOrder(polynomialInfo(ring, ring.polynomials(entries, 128)));
    if (action == "linear_cases" || action == "quadratic_cases")
        return labelOrder(lowDegreeCases(ring, request, action == "quadratic_cases"));
    if (action == "diagonal_first_integral_cases")
        return labelOrder(diagonalFirstIntegralCases(ring, request));
    if (action == "commuting_fields")
        return labelOrder(commutingFields(ring, ring.polynomials(entries), request.value("degree", 1u)));
    if (action == "darboux_search") return labelOrder(darbouxSearch(ring, request));
    if (action == "planar_darboux_lines") return labelOrder(planarDarbouxLines(ring, request));
    if (action == "verify_affine_flow") return labelOrder(verifyAffineFlow(ring, request));
    if (action == "search_flow_equivalence") return labelOrder(searchFlowEquivalence(ring, request));
    if (action == "verify_auxiliary_trajectory") return labelOrder(verifyAuxiliaryTrajectory(ring, request));
    if (action == "word_dependencies") return labelOrder(wordDependencies(ring, request));
    if (action == "linear_system_cases" || action == "rational_system_cases")
        return labelOrder(parameterLinearSystemCases(ring, request, action == "rational_system_cases"));
    if (action == "first_integrals")
        return labelOrder(firstIntegrals(ring, ring.polynomials(entries), request.at("degree").get<unsigned>()));
    if (action == "verify_darboux" || action == "verify_rational_integral" || action == "verify_invariant_ideal") {
        const auto field = ring.polynomials(entries);
        const auto supplied = ring.polynomials(request.at("rhs"));
        if (action == "verify_invariant_ideal")
            return labelOrder(verifyInvariantIdeal(ring, field, supplied));
        return labelOrder(verifyCandidate(ring, action, field, supplied));
    }
    if (action == "groebner" || action == "ideal_saturate") {
        auto eliminate = request.value("eliminate", std::size_t{0});
        auto generators = ring.polynomials(entries);
        if (action == "ideal_saturate") {
            if (ring.ids.size() < 2 || ring.order != Order::lex)
                throw Error(1, "Saturation needs lex order and a fresh auxiliary indeterminate listed first.");
            if (generators.size() == maxGenerators)
                throw Error(7, "Saturation exceeds the 16-generator bound after adding its auxiliary relation.");
            const auto denominatorInputs = ring.polynomials(request.at("rhs"), 1);
            if (denominatorInputs.size() != 1 || denominatorInputs.front().empty())
                throw Error(1, "Saturation needs one nonzero polynomial denominator.");
            const auto includesAuxiliary = [](const Polynomial& polynomial) {
                return std::any_of(polynomial.begin(), polynomial.end(),
                                   [](const auto& term) { return term.first[0] != 0; });
            };
            if (includesAuxiliary(denominatorInputs.front()) ||
                std::any_of(generators.begin(), generators.end(), includesAuxiliary))
                throw Error(1, "The auxiliary indeterminate cannot occur in the original ideal or denominator.");
            Monomial auxiliary{};
            auxiliary[0] = 1;
            auto relation = ring.constant(-1);
            ring.addScaled(relation, denominatorInputs.front(), auxiliary, 1);
            generators.push_back(relation);
            auto out = groebnerReport(ring, groebner(ring, generators), 1);
            out["auxiliary_relation"] = ring.source(relation);
            out["excluded_denominator"] = ring.source(denominatorInputs.front());
            out["projection_scope"] = "Ideal saturation by the denominator, computed by eliminating the auxiliary indeterminate. The open-set denominator exclusion remains applicable.";
            return labelOrder(std::move(out));
        }
        if (eliminate >= ring.ids.size() || (eliminate != 0 && ring.order != Order::lex))
            throw Error(1, "Elimination requires lex order and elimination of fewer than all ordered indeterminates.");
        return labelOrder(groebnerReport(ring, groebner(ring, generators), eliminate));
    }
    if (action == "ideal_reduce" || action == "polynomial_divide") {
        requireCount(1);
        const auto input = ring.polynomial(entries.at(0));
        const auto divisors = ring.polynomials(request.at("rhs"));
        if (action == "ideal_reduce") return labelOrder(idealReduce(ring, input, divisors));
        if (divisors.empty()) throw Error(1, "Polynomial division needs at least one divisor.");
        auto division = ring.divide(input, divisors);
        verifyCombination(ring, input, division.remainder, divisors, division.quotients);
        auto answer = result(ring, {division.remainder}, "algebraic_certificate_verified");
        answer["quotients"] = ring.sources(division.quotients);
        return labelOrder(std::move(answer));
    }
    if (action == "polynomial_factor" || action == "polynomial_squarefree") {
        requireCount(1);
        const auto input = ring.polynomial(entries.at(0));
        return labelOrder(polynomialFactorization(ring, input, action == "polynomial_squarefree",
                                                   request.value("names", Names{})));
    }
    if (action == "polynomial_gcd") {
        const auto rhs = request.find("rhs");
        requireCount(rhs == request.end() ? 2 : 1);
        const auto left = ring.polynomial(entries.at(0));
        auto right = ring.zero();
        if (rhs == request.end()) {
            right = ring.polynomial(entries.at(1));
        } else {
            const auto values = ring.polynomials(*rhs, 1);
            if (values.size() != 1) throw Error(1, "Polynomial GCD needs one polynomial in the rhs option.");
            right = values.front();
        }
        if (ring.ids.size() == 1) return labelOrder(result(ring, {ring.gcd(left, right)}));
        return labelOrder(multivariatePolynomialGcd(ring, left, right));
    }
    requireUnivariate();
    if (action == "polynomial_isolate_real") {
        requireCount(1);
        return labelOrder(isolateReal(ring, ring.polynomial(entries.at(0)), request.value("bits", 12u)));
    }
    if (action == "polynomial_discriminant") {
        requireCount(1);
        const auto input = ring.polynomial(entries.at(0));
        if (input.empty()) throw Error(1, "The zero polynomial has no discriminant.");
        const auto d = degree(input.rbegin()->first);
        Rational discriminant = 1;
        if (d > 1) {
            discriminant = resultant(ring, input, ring.derivative(input, 0)) / input.rbegin()->second;
            if ((d * (d - 1) / 2) % 2 == 1) discriminant = -discriminant;
        }
        return labelOrder(result(ring, {ring.constant(discriminant)}));
    }
    requireCount(2);
    const auto a = ring.polynomial(entries.at(0));
    const auto b = ring.polynomial(entries.at(1));
    if (action == "polynomial_resultant") return labelOrder(result(ring, {ring.constant(resultant(ring, a, b))}));
    const auto gcd = ring.gcd(a, b);
    if (a.empty() || b.empty()) return labelOrder(result(ring, {ring.zero()}));
    const auto lcm = ring.monic(ring.multiply(ring.exactQuotient(a, gcd), b));
    return labelOrder(result(ring, {lcm}));
}
}
