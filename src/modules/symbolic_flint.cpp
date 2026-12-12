#include "symbolic_flint.hpp"
#include "symbolic_polynomials.hpp"

#include <nlohmann/json.hpp>

#ifdef PENTA_HAVE_FLINT
#include <flint/fmpq.h>
#include <flint/fmpq_poly.h>
#include <flint/arb.h>
#include <flint/acb.h>
#include <flint/acb_hypgeom.h>
#include <flint/acb_poly.h>
#include <flint/acb_mat.h>
#include <flint/acb_calc.h>
#include <flint/arb_calc.h>
#include <flint/arb_mat.h>
#include <flint/arb_poly.h>
#include <flint/fmpq_mat.h>
#include <flint/fmpq_poly.h>
#include <flint/fmpz_poly.h>
#include <flint/fmpz_poly_factor.h>
#include <algorithm>
#include <cmath>
#include <exception>
#include <numeric>
#include <deque>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>
#endif

namespace penta::symbolic::core {
namespace {
using Json = nlohmann::json;
#ifdef PENTA_HAVE_FLINT
struct Rational {
    fmpq_t value;
    Rational() { fmpq_init(value); }
    ~Rational() { fmpq_clear(value); }
    Rational(const Rational& other) : Rational() { fmpq_set(value, other.value); }
    Rational& operator=(const Rational&) = delete;
};

struct Mat {
    fmpq_mat_t value;
    explicit Mat(slong n) { fmpq_mat_init(value, n, n); }
    ~Mat() { fmpq_mat_clear(value); }
    Mat(const Mat&) = delete;
    Mat& operator=(const Mat&) = delete;
};

struct Ball {
    arb_t value;
    Ball() { arb_init(value); }
    ~Ball() { arb_clear(value); }
    Ball(const Ball&) = delete;
    Ball(Ball&& other) noexcept : Ball() { arb_swap(value, other.value); }
    Ball& operator=(const Ball&) = delete;
};

struct Endpoint {
    arf_t value;
    Endpoint() { arf_init(value); }
    ~Endpoint() { arf_clear(value); }
    Endpoint(const Endpoint&) = delete;
    Endpoint& operator=(const Endpoint&) = delete;
};

struct Integer {
    fmpz_t value;
    Integer() { fmpz_init(value); }
    ~Integer() { fmpz_clear(value); }
    Integer(const Integer&) = delete;
    Integer& operator=(const Integer&) = delete;
};

// FLINT owns any returned character buffer. Keeping the allocator with the
// library also avoids handing a pointer across different Windows CRT heaps.
std::string flintText(char* raw) {
    const std::unique_ptr<char, decltype(&flint_free)> owned(raw, flint_free);
    if (!owned) throw Error(4, "FLINT returned no result text.");
    return owned.get();
}

Json base(std::string_view representation, std::string_view coverage) {
    return {{"execution", "completed"}, {"representation", representation},
            {"verification", "unchecked"}, {"coverage", coverage},
            {"coefficient_domain", "Q"},
            {"provider", {{"name", "flint"}, {"version", std::string(flint_version)}}}};
}

void readRationalGraph(const Json& graph, fmpq_t destination, unsigned maximumBits=1024) {
    if (graph.at("kind") != "rational")
        throw Error(1, "The requested FLINT algorithm requires exact rational entries over Q.");
    const auto numerator = graph.at("numerator").get<std::string>();
    const auto denominator = graph.at("denominator").get<std::string>();
    const auto source = numerator + '/' + denominator;
    if (fmpq_set_str(destination, source.c_str(), 10) != 0)
        throw Error(4, "FLINT rejected a canonical rational from the scalar graph.");
    if (fmpz_bits(fmpq_numref(destination)) > maximumBits || fmpz_bits(fmpq_denref(destination)) > maximumBits)
        throw Error(7, "The selected FLINT method limits each input coefficient to " + std::to_string(maximumBits) + " bits.");
}

void readRational(ScalarContext& context, const Json& entry, fmpq_t destination, unsigned maximumBits=1024) {
    if (!entry.is_string()) throw Error(1, "The optional FLINT adapter requires exact scalar source entries.");
    readRationalGraph(expressionGraph(context, context.parse(entry.get_ref<const std::string&>())), destination,maximumBits);
}

Json determinant(ScalarContext& context, const Json& request) {
    const auto rows = request.at("rows").get<std::size_t>();
    const auto columns = request.at("columns").get<std::size_t>();
    const auto& entries = request.at("entries");
    if (rows == 0 || rows > 16 || columns != rows || !entries.is_array() || entries.size() != rows * columns)
        throw Error(1, "FLINT determinant accepts a square 1..16 exact rational matrix.");
    const auto n = static_cast<slong>(rows);
    Mat matrix(n);
    for (slong i = 0; i < n; ++i)
        for (slong j = 0; j < n; ++j)
            readRational(context, entries.at(static_cast<std::size_t>(i*n+j)), fmpq_mat_entry(matrix.value, i, j));
    Rational answer;
    context.tick(256 + rows * rows * rows);
    fmpq_mat_det(answer.value, matrix.value);
    context.tick(256);
    // The native symbolic scalar transport caps rational source digit counts.
    const auto output = flintText(fmpq_get_str(nullptr, 10, answer.value));
    const auto separator = output.find('/');
    if ((separator == std::string::npos && output.size() > 1024) ||
        (separator != std::string::npos && (separator > 1024 || output.size()-separator-1 > 1024)))
        throw Error(7, "The exact FLINT determinant exceeds the native scalar transport bound.");
    auto value = base("exact_expression", "complete_within_stated_domain_or_search_class");
    value["entries"] = Json::array({context.source(context.rational(output))});
    value["rows"] = 1;
    value["columns"] = 1;
    value["method"] = "FLINT fmpq_mat_det over Q";
    return value;
}

Json dyadic(const Endpoint& endpoint) {
    Integer mantissa;
    Integer exponent;
    arf_get_fmpz_2exp(mantissa.value, exponent.value, endpoint.value);
    return {{"mantissa", flintText(fmpz_get_str(nullptr, 10, mantissa.value))},
            {"exponent2", flintText(fmpz_get_str(nullptr, 10, exponent.value))}};
}

Json squareRootBall(ScalarContext& context, const Json& request) {
    const auto& entries = request.at("entries");
    const auto bits = request.value("bits", std::size_t{128});
    if (!entries.is_array() || entries.size() != 1 || bits < 16 || bits > 4096)
        throw Error(1, "FLINT sqrt ball needs one exact rational and 16..4096 working precision bits.");
    Rational input;
    readRational(context, entries.at(0), input.value);
    if (fmpq_sgn(input.value) < 0)
        throw Error(2, "A real square-root enclosure requires a nonnegative rational.");
    const auto precision = static_cast<slong>(bits);
    Ball raw;
    Ball root;
    context.tick(256 + bits);
    arb_set_fmpq(raw.value, input.value, precision);
    arb_sqrt(root.value, raw.value, precision);
    context.tick(256);
    if (!arb_is_finite(root.value)) throw Error(4, "FLINT returned a nonfinite square-root enclosure.");
    Endpoint lower;
    Endpoint upper;
    arb_get_lbound_arf(lower.value, root.value, precision);
    arb_get_ubound_arf(upper.value, root.value, precision);
    const auto bounds = Json::array({dyadic(lower), dyadic(upper)});
    auto value = base("rigorous_enclosure", "complete_within_stated_domain_or_search_class");
    value["working_precision_bits"] = bits;
    value["value"] = {{"kind", "real_ball"}, {"bounds", bounds}};
    value["bounds"] = bounds;
    value["method"] = "FLINT Arb ball square root with directed rounding of both dyadic endpoints";
    const auto display = flintText(arb_get_str(root.value, static_cast<slong>(std::min<std::size_t>(36, bits / 3)), 0));
    value["text"] = "Certified real enclosure: " + display;
    return value;
}

using Balls = std::vector<Ball>;

struct IntervalExpression {
    enum class Operation { constant, coordinate, sum, product, power, abs, unary };
    using Unary = void (*)(arb_ptr, arb_srcptr, slong);
    enum class Domain { real, nonnegative, positive };

    Operation operation;
    std::size_t coordinate = 0;
    int exponent = 0;
    Unary unary = nullptr;
    Domain domain = Domain::real;
    Ball constant;
    std::vector<IntervalExpression> operands;

    IntervalExpression(const Json& graph, const std::vector<std::string>& variables, slong bits,
                       std::size_t& remaining, bool elementary = false) {
        if (remaining == 0) throw Error(7, "Interval certification exceeds its 2048-node expression budget.");
        --remaining;
        const auto kind = graph.at("kind").get<std::string>();
        if (kind == "rational") {
            operation = Operation::constant;
            Rational coefficient;
            readRationalGraph(graph, coefficient.value);
            arb_set_fmpq(constant.value, coefficient.value, bits);
            return;
        }
        if (elementary && kind == "constant" && graph.at("name") == "pi") {
            operation = Operation::constant;
            arb_const_pi(constant.value, bits);
            return;
        }
        if (kind == "symbol") {
            operation = Operation::coordinate;
            const auto variable = std::find(variables.begin(), variables.end(), graph.at("id").get<std::string>());
            if (variable == variables.end())
                throw Error(1, "Interval evaluation requires a bound for every free symbol.");
            coordinate = static_cast<std::size_t>(variable - variables.begin());
            return;
        }
        if (kind != "call")
            throw Error(1, "Interval evaluation requires expressions in its supported exact real domain.");
        const auto name = graph.at("name").get<std::string>();
        const auto& args = graph.at("args");
        if (name == "pow" && args.size() == 2) {
            operation = Operation::power;
            const auto& power = args.at(1);
            if (power.value("kind", std::string{}) != "rational" || power.at("denominator") != "1" ||
                power.at("numerator").get_ref<const std::string&>().size() > 3)
                throw Error(1, "Interval certification requires integer powers.");
            exponent = std::stoi(power.at("numerator").get<std::string>());
            if (exponent < -32 || exponent > 32)
                throw Error(7, "Interval certification limits individual powers to -32..32.");
            operands.emplace_back(args.at(0), variables, bits, remaining, elementary);
        } else if (name == "add" || name == "mul") {
            operation = name == "add" ? Operation::sum : Operation::product;
            for (const auto& arg : args) operands.emplace_back(arg, variables, bits, remaining, elementary);
        } else if (elementary && args.size()==1) {
            operation = name=="abs"?Operation::abs:Operation::unary;
            if (name=="sqrt") { unary=arb_sqrt; domain=Domain::nonnegative; }
            else if (name=="log") { unary=arb_log; domain=Domain::positive; }
            else if (name=="exp") unary=arb_exp;
            else if (name=="sin") unary=arb_sin;
            else if (name=="cos") unary=arb_cos;
            else if (name=="atan") unary=arb_atan;
            else if (name!="abs") throw Error(1, "Unsupported elementary function for a certified range: "+name);
            operands.emplace_back(args.front(), variables, bits, remaining, elementary);
        } else {
            throw Error(1, "Unsupported expression operation for interval evaluation: "+name);
        }
    }

    void requireAnalyticDomain() {
        if(operation==Operation::abs)
            throw Error(1,"Validated nonlinear flow requires analytic field components. Absolute value is unsupported.");
        if(domain==Domain::nonnegative)domain=Domain::positive;
        for(auto& operand:operands)operand.requireAnalyticDomain();
    }

    bool evaluate(ScalarContext& context, const Balls& input, arb_t result, slong bits) const {
        context.tick(1 + static_cast<std::size_t>(bits) / 32);
        switch (operation) {
        case Operation::constant:
            arb_set(result, constant.value);
            return true;
        case Operation::coordinate:
            arb_set(result, input[coordinate].value);
            return true;
        case Operation::power: {
            Ball base;
            if (!operands.front().evaluate(context, input, base.value, bits) ||
                (exponent < 0 && !arb_is_nonzero(base.value)))
                return false;
            arb_pow_ui(result, base.value, static_cast<ulong>(exponent < 0 ? -exponent : exponent), bits);
            if (exponent > 0 && exponent % 2 == 0 && arb_is_finite(result))
                arb_nonnegative_part(result,result);
            if (exponent < 0) arb_inv(result, result, bits);
            break;
        }
        case Operation::abs:
        case Operation::unary: {
            Ball argument;
            if (!operands.front().evaluate(context,input,argument.value,bits) ||
                (domain==Domain::positive && !arb_is_positive(argument.value)) ||
                (domain==Domain::nonnegative && !arb_is_nonnegative(argument.value)))
                return false;
            if (operation==Operation::abs) arb_abs(result,argument.value);
            else unary(result,argument.value,bits);
            break;
        }
        case Operation::sum:
        case Operation::product: {
            if (operation == Operation::sum) arb_zero(result);
            else arb_one(result);
            Ball part;
            for (const auto& operand : operands) {
                if (!operand.evaluate(context, input, part.value, bits)) return false;
                if (operation == Operation::sum) arb_add(result, result, part.value, bits);
                else arb_mul(result, result, part.value, bits);
            }
            break;
        }
        }
        return arb_is_finite(result) != 0;
    }
};

struct ExactInterval {
    Rational lower;
    Rational upper;
};

using Box = std::vector<ExactInterval>;

void midpoint(Rational& center, const ExactInterval& range) {
    fmpq_add(center.value, range.lower.value, range.upper.value);
    fmpq_div_2exp(center.value, center.value, 1);
}

Json bounds(const Balls& entries, slong bits) {
    auto result = Json::array();
    Endpoint lower;
    Endpoint upper;
    for (const auto& entry : entries) {
        arb_get_lbound_arf(lower.value, entry.value, bits);
        arb_get_ubound_arf(upper.value, entry.value, bits);
        result.push_back(Json::array({dyadic(lower), dyadic(upper)}));
    }
    return result;
}

struct Enclosure {
    Balls lower, upper, box, center;
    std::vector<Rational> exactCenter;

    Enclosure(const Box& domain, slong bits)
        : lower(domain.size()), upper(domain.size()), box(domain.size()), center(domain.size()),
          exactCenter(domain.size()) {
        for (std::size_t i = 0; i < domain.size(); ++i) {
            arb_set_fmpq(lower[i].value, domain[i].lower.value, bits);
            arb_set_fmpq(upper[i].value, domain[i].upper.value, bits);
            arb_union(box[i].value, lower[i].value, upper[i].value, bits);
            midpoint(exactCenter[i], domain[i]);
            arb_set_fmpq(center[i].value, exactCenter[i].value, bits);
        }
    }
};

Json exactSpdLeadingMinors(ScalarContext& context, const Mat& input, std::size_t dimension,
                           std::string_view description) {
    for (std::size_t i = 0; i < dimension; ++i)
        for (std::size_t j = 0; j < i; ++j)
            if (!fmpq_equal(fmpq_mat_entry(input.value, i, j), fmpq_mat_entry(input.value, j, i)))
                throw Error(1, std::string(description) + " must be exactly symmetric.");
    Json minors = Json::array();
    for (std::size_t width = 1; width <= dimension; ++width) {
        context.tick(width * width * width);
        Mat leading(static_cast<slong>(width));
        for (std::size_t i = 0; i < width; ++i)
            for (std::size_t j = 0; j < width; ++j)
                fmpq_set(fmpq_mat_entry(leading.value, i, j), fmpq_mat_entry(input.value, i, j));
        Rational minor;
        fmpq_mat_det(minor.value, leading.value);
        if (fmpq_sgn(minor.value) <= 0)
            throw Error(1, std::string(description) + " must be exactly positive definite.");
        minors.push_back(flintText(fmpq_get_str(nullptr, 10, minor.value)));
    }
    return minors;
}

// Supply an exact rational symmetric P, then apply Sylvester's criterion
// without rounding. The interval operations below only use its Arb enclosure.
class LyapunovMetric {
public:
    LyapunovMetric(ScalarContext& context, const Json& request, std::size_t dimension, slong bits)
        : matrix(dimension * dimension) {
        const auto input = request.find("lyapunov_p");
        supplied = input != request.end();
        if (supplied && (!input->is_array() || input->size() != dimension * dimension))
            throw Error(1, "lyapunov_p must be an exact rational square matrix matching the field dimension.");
        Mat exact(static_cast<slong>(dimension));
        for (std::size_t i = 0; i < dimension; ++i) {
            auto row = Json::array();
            for (std::size_t j = 0; j < dimension; ++j) {
                const auto index = i * dimension + j;
                auto* value = fmpq_mat_entry(exact.value, i, j);
                if (supplied) readRational(context, input->at(index), value);
                else if (i == j) fmpq_one(value);
                arb_set_fmpq(matrix[index].value, value, bits);
                row.push_back(flintText(fmpq_get_str(nullptr, 10, value)));
            }
            entries.push_back(std::move(row));
        }
        leadingMinors = exactSpdLeadingMinors(context, exact, dimension, "lyapunov_p");
    }

    bool supplied = false;
    Balls matrix;
    Json entries = Json::array();
    Json leadingMinors = Json::array();
};

class EquilibriumCertificate {
public:
    EquilibriumCertificate(ScalarContext& context, const Json& request,
                           const std::vector<std::string>& variables, slong bits)
        : context_(context), bits_(bits), dimension_(variables.size()),
          metric_(context, request, dimension_, bits) {
        std::size_t remaining = 2048;
        const auto append = [&](std::vector<IntervalExpression>& output, const Expr& expression) {
            output.emplace_back(expressionGraph(context_, expression), variables, bits_, remaining);
        };
        for (const auto& entry : request.at("entries")) {
            if (!entry.is_string()) throw Error(1, "Interval field entries must be exact symbolic source.");
            const auto expression = context_.parse(entry.get_ref<const std::string&>());
            append(field_, expression);
            for (const auto& id : variables) append(jacobian_, context_.diff(expression, id));
        }
        for (const auto& condition : context_.conditions()) {
            if (condition.relation != "nonzero" && condition.relation != "positive" &&
                condition.relation != "nonnegative")
                throw Error(1, "Interval certification cannot verify the supplied branch condition.");
            conditions_.push_back(condition.relation);
            append(guards_, condition.expression);
        }
    }

    void cover(const Box& domain, std::size_t leafBudget, Json& leaves) {
        auto result = certify(domain);
        if (result.at("outcome") != "inconclusive" || leafBudget == 1) {
            auto exactBox = Json::array();
            for (const auto& interval : domain)
                exactBox.push_back(Json::array({rationalText(interval.lower), rationalText(interval.upper)}));
            result["box"] = std::move(exactBox);
            leaves.push_back(std::move(result));
            return;
        }
        const auto coordinate = widestCoordinate(domain);
        Rational middle;
        midpoint(middle, domain[coordinate]);
        auto left = domain;
        auto right = domain;
        fmpq_set(left[coordinate].upper.value, middle.value);
        fmpq_set(right[coordinate].lower.value, middle.value);
        cover(left, leafBudget / 2, leaves);
        cover(right, leafBudget - leafBudget / 2, leaves);
    }

private:
    static std::string rationalText(const Rational& value) {
        return flintText(fmpq_get_str(nullptr, 10, value.value));
    }

    static std::size_t widestCoordinate(const Box& domain) {
        std::size_t coordinate = 0;
        Rational widest;
        Rational width;
        for (std::size_t i = 0; i < domain.size(); ++i) {
            fmpq_sub(width.value, domain[i].upper.value, domain[i].lower.value);
            if (fmpq_cmp(width.value, widest.value) > 0) {
                fmpq_set(widest.value, width.value);
                coordinate = i;
            }
        }
        return coordinate;
    }

    bool evaluate(const std::vector<IntervalExpression>& expressions, const Balls& input,
                  Balls& output) const {
        for (std::size_t i = 0; i < expressions.size(); ++i)
            if (!expressions[i].evaluate(context_, input, output[i].value, bits_)) return false;
        return true;
    }

    bool validDomain(const Balls& box) const {
        Balls values(guards_.size());
        if (!evaluate(guards_, box, values)) return false;
        for (std::size_t i = 0; i < values.size(); ++i) {
            const int valid = conditions_[i] == "nonzero" ? arb_is_nonzero(values[i].value) :
                              conditions_[i] == "positive" ? arb_is_positive(values[i].value) :
                              arb_is_nonnegative(values[i].value);
            if (!valid) return false;
        }
        return true;
    }

    bool preconditioner(const Enclosure& enclosure, Mat& inverse) const {
        Balls derivative(dimension_ * dimension_);
        if (!evaluate(jacobian_, enclosure.center, derivative)) return false;
        Mat matrix(static_cast<slong>(dimension_));
        for (std::size_t i = 0; i < dimension_; ++i) {
            for (std::size_t j = 0; j < dimension_; ++j) {
                auto* value = arb_midref(derivative[i * dimension_ + j].value);
                // Conversion to fmpq expands the dyadic exponent into an integer.
                // Cap that expansion before calling the exact matrix inverse.
                const auto magnitude = arf_is_zero(value) ? 0 : arf_abs_bound_lt_2exp_si(value);
                if (magnitude < -16384 || magnitude > 16384)
                    throw Error(7, "The point Jacobian exceeds the bounded exact preconditioner exponent range.");
                arf_get_fmpq(fmpq_mat_entry(matrix.value, i, j), value);
            }
        }
        if (!fmpq_mat_inv(inverse.value, matrix.value)) return false;
        for (std::size_t i = 0; i < dimension_; ++i) {
            for (std::size_t j = 0; j < dimension_; ++j) {
                const auto* value = fmpq_mat_entry(inverse.value, i, j);
                if (fmpz_bits(fmpq_numref(value)) > 4096 || fmpz_bits(fmpq_denref(value)) > 4096)
                    throw Error(7, "An exact preconditioner entry exceeds its 4096-bit certificate bound.");
            }
        }
        return true;
    }

    Json stability(const Balls& derivative) const {
        auto result = Json{{"outcome", "inconclusive"},
            {"test", "Exact rational Sylvester check for P and interval LDL^T of -(J^T P + P J)"},
            {"lyapunov_p", metric_.entries}, {"lyapunov_p_supplied", metric_.supplied},
            {"positive_leading_principal_minors", metric_.leadingMinors}};
        if (dimension_ == 1 && arb_is_positive(derivative.front().value)) {
            result["outcome"] = "unstable";
            result["test"] = "F'(x*) > 0 in the certified root box";
            return result;
        }

        const auto n = dimension_;
        context_.tick(n * n * n * (1 + static_cast<std::size_t>(bits_) / 32));
        auto negativeForm = Balls(n * n);
        for (std::size_t i = 0; i < n; ++i) {
            for (std::size_t j = 0; j <= i; ++j) {
                const auto bound = negativeForm[i * n + j].value;
                for (std::size_t k = 0; k < n; ++k) {
                    arb_submul(bound, derivative[k * n + i].value, metric_.matrix[k * n + j].value, bits_);
                    arb_submul(bound, metric_.matrix[i * n + k].value, derivative[k * n + j].value, bits_);
                }
                if (i != j) arb_set(negativeForm[j * n + i].value, bound);
            }
        }
        result["negative_lyapunov_form_bounds_row_major"] = bounds(negativeForm, bits_);

        // Interval elimination encloses the scalar LDL^T recurrence uniformly
        // for every Jacobian in the box. Each strictly positive pivot certifies
        // the corresponding leading block and permits the next division.
        auto diagonal = Balls(n);
        auto lower = Balls(n * n);
        Ball scratch;
        Ball weighted;
        for (std::size_t i = 0; i < n; ++i) {
            auto pivot = diagonal[i].value;
            arb_set(pivot, negativeForm[i * n + i].value);
            for (std::size_t k = 0; k < i; ++k) {
                arb_sqr(scratch.value, lower[i * n + k].value, bits_);
                arb_submul(pivot, scratch.value, diagonal[k].value, bits_);
            }
            if (!arb_is_positive(pivot)) {
                result["reason"] = "positive_lyapunov_pivot_not_verified";
                result["failed_pivot"] = i + 1;
                return result;
            }
            for (std::size_t j = i + 1; j < n; ++j) {
                auto entry = lower[j * n + i].value;
                arb_set(entry, negativeForm[j * n + i].value);
                for (std::size_t k = 0; k < i; ++k) {
                    arb_mul(weighted.value, lower[j * n + k].value, diagonal[k].value, bits_);
                    arb_submul(entry, weighted.value, lower[i * n + k].value, bits_);
                }
                arb_div(entry, entry, pivot, bits_);
            }
        }

        auto margins = Balls(n);
        bool gershgorin = true;
        for (std::size_t i = 0; i < n; ++i) {
            auto margin = margins[i].value;
            arb_set(margin, negativeForm[i * n + i].value);
            for (std::size_t j = 0; j < n; ++j) {
                if (i == j) continue;
                arb_abs(scratch.value, negativeForm[i * n + j].value);
                arb_sub(margin, margin, scratch.value, bits_);
            }
            gershgorin = gershgorin && arb_is_positive(margin);
        }
        result["outcome"] = "locally_exponentially_stable";
        result["positive_ldlt_pivots"] = bounds(diagonal, bits_);
        if (gershgorin) result["positive_gershgorin_margins"] = bounds(margins, bits_);
        return result;
    }

    Json certify(const Box& domain) const {
        context_.tick(128 + static_cast<std::size_t>(bits_));
        Enclosure enclosure(domain, bits_);
        if (!validDomain(enclosure.box))
            return {{"outcome", "inconclusive"}, {"reason", "domain_condition_not_verified"}};
        Balls values(dimension_);
        if (!evaluate(field_, enclosure.box, values))
            return {{"outcome", "inconclusive"}, {"reason", "field_enclosure_not_finite_or_possible_pole"}};
        for (std::size_t i = 0; i < dimension_; ++i)
            if (arb_is_nonzero(values[i].value))
                return {{"outcome", "excluded"}, {"reason", "a_field_component_excludes_zero"},
                        {"component", i + 1}, {"field_bounds", bounds(values, bits_)}};
        Balls jacobian(dimension_ * dimension_);
        if (!evaluate(jacobian_, enclosure.box, jacobian))
            return {{"outcome", "inconclusive"}, {"reason", "jacobian_enclosure_not_finite_or_possible_pole"}};
        Mat inverse(static_cast<slong>(dimension_));
        if (!preconditioner(enclosure, inverse))
            return {{"outcome", "inconclusive"}, {"reason", "point_jacobian_singular_or_unavailable"}};
        Balls atCenter(dimension_);
        if (!evaluate(field_, enclosure.center, atCenter))
            return {{"outcome", "inconclusive"}, {"reason", "center_evaluation_unavailable"}};

        auto inverseRows = Json::array();
        auto center = Json::array();
        Balls preconditionerBalls(dimension_ * dimension_);
        for (std::size_t i = 0; i < dimension_; ++i) {
            auto row = Json::array();
            for (std::size_t j = 0; j < dimension_; ++j) {
                const auto* entry = fmpq_mat_entry(inverse.value, i, j);
                arb_set_fmpq(preconditionerBalls[i * dimension_ + j].value, entry, bits_);
                row.push_back(flintText(fmpq_get_str(nullptr, 10, entry)));
            }
            inverseRows.push_back(std::move(row));
            center.push_back(rationalText(enclosure.exactCenter[i]));
        }

        // On the exact convex box X, the mean-value bound encloses the image of
        // g(x) = x - C F(x) in K(X). The verified infinity norm bounds its
        // Lipschitz constant. Strict inclusion plus contraction gives a unique
        // fixed point, and C is invertible over Q, so it is a zero of F.
        Balls image(dimension_);
        Balls rowSums(dimension_);
        Balls displacement(dimension_);
        Ball identityMinusProduct;
        Ball absolute;
        Ball one;
        arb_one(one.value);
        for (std::size_t j = 0; j < dimension_; ++j)
            arb_sub(displacement[j].value, enclosure.box[j].value, enclosure.center[j].value, bits_);
        for (std::size_t i = 0; i < dimension_; ++i) {
            arb_set(image[i].value, enclosure.center[i].value);
            for (std::size_t j = 0; j < dimension_; ++j) {
                arb_submul(image[i].value, preconditionerBalls[i * dimension_ + j].value,
                           atCenter[j].value, bits_);
            }
            for (std::size_t j = 0; j < dimension_; ++j) {
                arb_set_ui(identityMinusProduct.value, i == j ? 1 : 0);
                for (std::size_t k = 0; k < dimension_; ++k)
                    arb_submul(identityMinusProduct.value, preconditionerBalls[i * dimension_ + k].value,
                               jacobian[k * dimension_ + j].value, bits_);
                arb_abs(absolute.value, identityMinusProduct.value);
                arb_add(rowSums[i].value, rowSums[i].value, absolute.value, bits_);
                arb_addmul(image[i].value, identityMinusProduct.value, displacement[j].value, bits_);
            }
            if (!arb_lt(rowSums[i].value, one.value))
                return {{"outcome", "inconclusive"}, {"reason", "contraction_not_verified"}};
            // Compare with the exact endpoint enclosures. Containment in the
            // outward-rounded evaluation hull alone would be insufficient.
            if (!arb_gt(image[i].value, enclosure.lower[i].value) ||
                !arb_lt(image[i].value, enclosure.upper[i].value))
                return {{"outcome", "inconclusive"}, {"reason", "strict_interior_inclusion_not_verified"}};
        }
        return {{"outcome", "unique_equilibrium"}, {"center", std::move(center)},
                {"preconditioner", std::move(inverseRows)}, {"image_bounds", bounds(image, bits_)},
                {"contraction_row_sum_bounds", bounds(rowSums, bits_)},
                {"jacobian_bounds_row_major", bounds(jacobian, bits_)}, {"stability", stability(jacobian)}};
    }

    ScalarContext& context_;
    slong bits_;
    std::size_t dimension_;
    LyapunovMetric metric_;
    std::vector<IntervalExpression> field_, jacobian_, guards_;
    std::vector<std::string> conditions_;
};

std::string exactEndpoint(ScalarContext& context, const arf_t number) {
    Integer mantissa;
    Integer exponent;
    arf_get_fmpz_2exp(mantissa.value,exponent.value,number);
    if (!fmpz_fits_si(exponent.value))
        throw Error(7,"The enclosure endpoint exceeds the exact scalar exponent allowance.");
    const auto shift=fmpz_get_si(exponent.value);
    if (shift < -12000 || shift > 12000)
        throw Error(7,"The enclosure endpoint exceeds the exact scalar exponent allowance.");
    Rational fraction;
    fmpq_set_fmpz(fraction.value,mantissa.value);
    if (shift<0) fmpq_div_2exp(fraction.value,fraction.value,static_cast<ulong>(-shift));
    else fmpq_mul_2exp(fraction.value,fraction.value,static_cast<ulong>(shift));
    return context.source(context.rational(flintText(fmpq_get_str(nullptr,10,fraction.value))));
}

#include "symbolic_complex_enclosure.inc"
#include "symbolic_special_function_enclosure.inc"
#include "symbolic_complex_spectrum.inc"
#include "symbolic_complex_matrix_function.inc"
#include "symbolic_fuchsian_transport.inc"
#include "symbolic_fuchsian_singular_connection.inc"
#include "symbolic_irregular_polynomial.inc"
#include "symbolic_irregular_stokes.inc"
#include "symbolic_irregular_auto.inc"
#include "symbolic_coupled_stokes.inc"
#include "symbolic_irregular_riccati.inc"
#include "symbolic_certified_linear_flow.inc"
#include "symbolic_certified_nonlinear_flow.inc"
#include "symbolic_propagated_delay_flow.inc"
#include "symbolic_certified_history_delay.inc"
#include "symbolic_trapping_region.inc"
#include "symbolic_periodic_exclusion.inc"
#include "symbolic_periodic_orbit.inc"
#include "symbolic_periodic_curve.inc"
#include "symbolic_periodic_discovery.inc"
#include "symbolic_spatial_orbit_discovery.inc"

Json certifyRange(ScalarContext& context, const Json& request) {
    const auto variables=request.at("variables").get<std::vector<std::string>>();
    const auto dimension=variables.size();
    const auto bits=request.value("bits",std::size_t{128});
    const auto& entries=request.at("entries");
    const auto& lower=request.at("lower");
    const auto& upper=request.at("upper");
    if (context.complex() || context.approximate() || dimension==0 || dimension>4 ||
        !entries.is_array() || entries.size()!=1 || !lower.is_array() || !upper.is_array() ||
        lower.size()!=dimension || upper.size()!=dimension || bits<32 || bits>4096)
        throw Error(1,"Range certification needs one exact real expression, a box of dimension 1..4 and 32..4096 bits.");
    auto sorted=variables;
    std::sort(sorted.begin(),sorted.end());
    if (std::adjacent_find(sorted.begin(),sorted.end())!=sorted.end())
        throw Error(1,"Range certification coordinate symbols must be distinct.");
    const auto precision=static_cast<slong>(bits);
    Box box(dimension);
    for (std::size_t i=0;i<dimension;++i) {
        (void)context.variable(variables[i]);
        readRational(context,lower.at(i),box[i].lower.value);
        readRational(context,upper.at(i),box[i].upper.value);
        if (fmpq_cmp(box[i].lower.value,box[i].upper.value)>0)
            throw Error(1,"Each exact lower endpoint must be less than or equal to its upper endpoint.");
    }
    const Enclosure domainBox(box,precision);
    std::size_t remaining=2048;
    const auto expression=context.parse(entries.at(0).get<std::string>());
    const IntervalExpression evaluator(expressionGraph(context,expression),variables,precision,remaining,true);
    if (context.approximate()) throw Error(1,"Range certification requires exact inputs.");
    auto result=base("rigorous_enclosure","partial");
    result["working_precision_bits"]=bits;
    result["method"]="FLINT Arb natural interval extension with directed dyadic endpoints";
    auto conditions=Json::array();
    for (const auto& guard : context.conditions())
        conditions.push_back({{"relation",guard.relation},{"expression",context.source(guard.expression)}});
    result["input"]={{"entries",entries},{"variables",variables},{"lower",lower},{"upper",upper},
                     {"conditions",conditions}};
    const auto unresolved=[&](const char* diagnostic) {
        result["execution"]="partial";
        result["outcome"]="inconclusive";
        result["evidence"]="unchecked";
        result["diagnostic"]=diagnostic;
        result["conditions"]=conditions;
        return result;
    };
    for (const auto& guard : context.conditions()) {
        IntervalExpression test(expressionGraph(context,guard.expression),variables,precision,remaining,true);
        Ball evaluated;
        if (!test.evaluate(context,domainBox.box,evaluated.value,precision))
            return unresolved("The interval evaluator could not bound a domain condition.");
        const auto& name=guard.relation;
        const bool verified=(name=="nonzero" && arb_is_nonzero(evaluated.value)) ||
                            (name=="nonnegative" && arb_is_nonnegative(evaluated.value)) ||
                            ((name=="positive" || name=="branch") && arb_is_positive(evaluated.value));
        if (!verified) return unresolved("The supplied box could not be certified to satisfy every domain condition.");
    }
    Ball image;
    if (!evaluator.evaluate(context,domainBox.box,image.value,precision))
        return unresolved("The interval evaluator could not bound the expression over the whole box.");
    Endpoint left;
    Endpoint right;
    arb_get_interval_arf(left.value,right.value,image.value,precision);
    result["coverage"]="complete_for_declared_scope";
    result["verification"]="interval_certified";
    result["evidence"]="interval_certified";
    result["outcome"]="enclosed";
    result["bounds"]=Json::array({dyadic(left),dyadic(right)});
    result["entries"]=Json::array({exactEndpoint(context,left.value),exactEndpoint(context,right.value)});
    result["rows"]=2;
    result["columns"]=1;
    // The exact endpoint values are closed scalars. Conditions belong to the
    // certified input box and are recorded in the input and certificate data.
    result["conditions"]=Json::array();
    return result;
}

#include "symbolic_scalar_root.inc"
#include "symbolic_validated_quadrature.inc"

Json certifyEquilibrium(ScalarContext& context, const Json& request) {
    const auto variables = request.at("variables").get<std::vector<std::string>>();
    const auto dimension = variables.size();
    const auto bits = request.value("bits", std::size_t{128});
    const auto maxBoxes = request.value("boxes", std::size_t{1});
    const auto& entries = request.at("entries");
    const auto& lower = request.at("lower");
    const auto& upper = request.at("upper");
    if (context.complex() || context.approximate() || dimension == 0 || dimension > 4 ||
        !entries.is_array() || entries.size() != dimension || !lower.is_array() || !upper.is_array() ||
        lower.size() != dimension || upper.size() != dimension || bits < 32 || bits > 4096 ||
        maxBoxes < 1 || maxBoxes > 64)
        throw Error(1, "Certification needs an exact real field and box of dimension 1..4, 32..4096 bits and 1..64 boxes.");
    auto sorted = variables;
    std::sort(sorted.begin(), sorted.end());
    if (std::adjacent_find(sorted.begin(), sorted.end()) != sorted.end())
        throw Error(1, "Certification state coordinates must be distinct symbolic variables.");
    Box box(dimension);
    for (std::size_t i = 0; i < dimension; ++i) {
        (void)context.variable(variables[i]);
        readRational(context, lower.at(i), box[i].lower.value);
        readRational(context, upper.at(i), box[i].upper.value);
        if (fmpq_cmp(box[i].lower.value, box[i].upper.value) >= 0)
            throw Error(1, "Each exact lower endpoint must be strictly less than its upper endpoint.");
    }
    const auto precision = static_cast<slong>(bits);
    EquilibriumCertificate certificate(context, request, variables, precision);
    auto leaves = Json::array();
    certificate.cover(box, maxBoxes, leaves);
    const auto count = [&leaves](std::string_view outcome) {
        return std::count_if(leaves.begin(), leaves.end(),
                             [outcome](const Json& leaf) { return leaf.at("outcome") == outcome; });
    };
    const auto unresolved = count("inconclusive");
    const auto unique = count("unique_equilibrium");
    const bool complete = unresolved == 0;
    auto result = base("equilibrium_certificate", complete ? "complete_for_declared_scope" : "partial");
    const auto outcome = !complete ? "inconclusive" : unique == 0 ? "excluded" :
                         unique == 1 ? "unique_equilibrium" : "multiple_equilibria";
    result["certificate_version"] = 1;
    result["outcome"] = outcome;
    result["working_precision_bits"] = bits;
    result["max_boxes"] = maxBoxes;
    result["method"] = "Arb Krawczyk with exact rational nonsingular preconditioner and verified infinity-norm contraction";
    result["input"] = {{"entries", entries}, {"variables", variables}, {"lower", lower}, {"upper", upper}};
    auto conditions = Json::array();
    for (const auto& guard : context.conditions())
        conditions.push_back({{"relation", guard.relation}, {"expression", context.source(guard.expression)}});
    result["input"]["conditions"] = conditions;
    if (request.contains("lyapunov_p")) result["input"]["lyapunov_p"] = request.at("lyapunov_p");
    result["conditions"] = std::move(conditions);
    result["certified_unique_boxes"] = unique;
    result["excluded_boxes"] = count("excluded");
    result["unresolved_boxes"] = unresolved;
    if (complete) result["equilibrium_count"] = unique;
    if (complete || unique != 0 || result.at("excluded_boxes") != 0)
        result["verification"] = "interval_certified";
    result["evidence"] = result.at("verification");
    result["cover"] = std::move(leaves);
    result["text"] = !complete ? "Equilibrium count remains inconclusive on part of the supplied box." :
                     unique == 0 ? "Certified absence of equilibria in the supplied box." :
                     unique == 1 ? "Exactly one equilibrium certified in the supplied box." :
                     std::to_string(unique) + " equilibria certified in the supplied box.";
    if (complete && unique == 1) {
        for (const auto& item : result.at("cover")) {
            if (item.at("outcome") != "unique_equilibrium") continue;
            result["stability"] = item.at("stability");
            const auto classification = item.at("stability").at("outcome");
            if (classification == "locally_exponentially_stable")
                result["text"] = result.at("text").get<std::string>() + " Local exponential stability certified.";
            else if (classification == "unstable")
                result["text"] = result.at("text").get<std::string>() + " Local instability certified.";
            else result["text"] = result.at("text").get<std::string>() + " The stability test was inconclusive.";
            break;
        }
    }
    result["latex"] = "\\text{" + result.at("text").get<std::string>() + '}';
    return result;
}

#endif
}

std::optional<nlohmann::json> executeFlint(ScalarContext& context, const nlohmann::json& request,
                                          std::string_view action) {
    if (action != "scan_spatial_orbits" && action != "search_spatial_orbits" && action != "discover_spatial_orbit" &&
        action != "discover_periodic_orbit" && action != "certify_periodic_curve" &&
        action != "certify_periodic_orbit" && action != "certify_trapping_region" &&
        action != "certified_history_delay_events" && action != "exclude_periodic_orbits" &&
        action != "certify_nonlinear_flow" && action != "certify_linear_flow" &&
        action != "flint_determinant" && action != "flint_sqrt_ball" &&
        action != "certify_equilibrium" && action != "certify_range" && action != "complex_enclosure" &&
        action != "special_function_enclosure" && action != "fuchsian_matrix_transport" &&
        action != "irregular_auto_connection" &&
        action != "irregular_polynomial_connection" &&
        action != "fuchsian_singular_connection" && action != "irregular_stokes_connection" &&
        action != "coupled_stokes_connection" && action != "irregular_riccati_connection" &&
        action != "certify_root" && action != "complex_spectrum" &&
        action != "certify_integral" && action != "complex_matrix_function") return {};
#ifdef PENTA_HAVE_FLINT
    if (action == "scan_spatial_orbits") return spatial_orbit::regional::scan(context,request);
    if (action == "search_spatial_orbits") return spatial_orbit::discover(context,request,true);
    if (action == "discover_spatial_orbit") return spatial_orbit::discover(context,request);
    if (action == "discover_periodic_orbit") return periodic_discovery::discover(context,request);
    if (action == "certify_periodic_curve") return periodic_curve::certify(context,request);
    if (action == "certify_periodic_orbit") return periodic_orbit::certify(context,request);
    if (action == "certify_trapping_region") return trapping_region::certify(context,request);
    if (action == "exclude_periodic_orbits") return periodic_exclusion::certify(context,request);
    if (action == "certified_history_delay_events") return certified_history_delay::certify(context,request);
    if (action == "certify_nonlinear_flow") return nonlinear_flow::certify(context,request);
    if (action == "certify_linear_flow") return certifyLinearFlow(context, request);
    if (action == "flint_determinant") return determinant(context, request);
    if (action == "flint_sqrt_ball") return squareRootBall(context, request);
    if (action == "certify_range") return certifyRange(context, request);
    if (action == "certify_root") return scalar_root::certify(context,request);
    if (action == "certify_integral") return quadrature::integrate(context,request);
    if (action == "complex_enclosure") return complexEnclosure(context,request);
    if (action == "special_function_enclosure") return special_function::enclose(context,request);
    if (action == "fuchsian_matrix_transport") return fuchsian_transport::enclose(context,request);
    if (action == "irregular_auto_connection") return irregular_auto::enclose(context,request);
    if (action == "irregular_polynomial_connection") return irregular_polynomial::enclose(context,request);
    if (action == "fuchsian_singular_connection") return fuchsian_singular_connection::enclose(context,request);
    if (action == "irregular_stokes_connection") return irregular_stokes::enclose(context,request);
    if (action == "coupled_stokes_connection") return coupled_stokes::enclose(context,request);
    if (action == "irregular_riccati_connection") return irregular_riccati::enclose(context,request);
    if (action == "complex_spectrum") return complexSpectrum(context,request);
    if (action == "complex_matrix_function") return complexMatrixFunction(context,request);
    return certifyEquilibrium(context, request);
#else
    (void)context;
    (void)request;
    return Json{{"execution", "unavailable_provider"},
                {"diagnostic", "This build omits the optional FLINT symbolic adapter."},
                {"provider", {{"name", "flint"}, {"version", ""}}}};
#endif
}
}
