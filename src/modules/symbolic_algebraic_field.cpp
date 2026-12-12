#include "symbolic_algebraic_field.hpp"
#include "symbolic_quadratic_field.hpp"
#include "symbolic_polynomials.hpp"
#ifdef PENTA_HAVE_FLINT
#include "symbolic_modular_matrix.hpp"
#endif

#ifdef PENTA_HAVE_FLINT
#include <flint/fmpq.h>
#include <flint/fmpq_mat.h>
#include <flint/fmpq_poly.h>
#include <flint/fmpz.h>
#include <flint/fmpz_poly.h>
#include <flint/fmpz_poly_factor.h>
#include <flint/qqbar.h>
#include <flint/nmod_poly.h>
#include <flint/nmod_poly_factor.h>
#include <flint/fq_nmod.h>
#include <flint/fq_nmod_poly.h>
#include <flint/fq_nmod_poly_factor.h>

#include <array>
#include <cstdint>
#include <functional>
#include <numeric>
#include <set>
#include <span>
#include <memory>
#endif

namespace penta::symbolic::core {
#ifdef PENTA_HAVE_FLINT
namespace {

using Json = nlohmann::json;
using Integer = boost::multiprecision::cpp_int;
using Rational = boost::multiprecision::cpp_rational;
using Polynomial = std::vector<Rational>;
using quadratic_field::CertifiedMatrix;

constexpr std::size_t maximumDegree = 32;
constexpr std::size_t maximumCompositumDegreeProduct = 64;
constexpr std::size_t maximumModulusBits = 256;
constexpr std::size_t maximumCoefficientBits = 4096;
constexpr std::size_t maximumEntries = 256;
constexpr std::size_t maximumReportBytes = 4 * 1024 * 1024;

void checkBits(const Integer& value, std::size_t bits, const char* message) {
    if (value != 0 && boost::multiprecision::msb(abs(value)) >= bits) throw Error(7, message);
}

void checkCoefficient(const Rational& value) {
    constexpr auto message = "An algebraic field rational coefficient exceeds 4096 bits.";
    checkBits(numerator(value), maximumCoefficientBits, message);
    checkBits(denominator(value), maximumCoefficientBits, message);
}

Rational rational(ScalarContext& context, const Json& input) {
    const auto exact = expressionGraph(context, input.is_string()
        ? context.parse(input.get_ref<const std::string&>())
        : input.is_number_integer() || input.is_number_unsigned()
            ? context.rational(input.dump())
            : throw Error(1, "Supply exact rational data as integer values or exact source."));
    if (exact.at("kind") != "rational")
        throw Error(1, "The modulus and isolating interval must have exact rational coefficients.");
    const Rational value = Rational(Integer(exact.at("numerator").get<std::string>()))
        / Integer(exact.at("denominator").get<std::string>());
    checkCoefficient(value);
    return value;
}

void trim(Polynomial& p) {
    while (!p.empty() && p.back() == 0) p.pop_back();
}

Rational coefficient(const Polynomial& p, std::size_t i) {
    return i < p.size() ? p[i] : Rational{};
}

struct Number {
    Polynomial coefficients;

    Number() = default;
    explicit Number(int value) {
        if (value != 0) coefficients.emplace_back(value);
    }
    explicit Number(Polynomial value) : coefficients(std::move(value)) {
        trim(coefficients);
    }

    bool operator==(const Number&) const = default;
};

using FieldBinding = std::pair<std::string_view, Number>;

struct FlintRational {
    fmpq_t value;

    FlintRational() { fmpq_init(value); }
    ~FlintRational() { fmpq_clear(value); }
    FlintRational(const FlintRational&) = delete;
    FlintRational& operator=(const FlintRational&) = delete;
};

struct FlintRationalPolynomial {
    fmpq_poly_t value;

    FlintRationalPolynomial() { fmpq_poly_init(value); }
    ~FlintRationalPolynomial() { fmpq_poly_clear(value); }
    FlintRationalPolynomial(const FlintRationalPolynomial&) = delete;
    FlintRationalPolynomial& operator=(const FlintRationalPolynomial&) = delete;
};

struct FlintRationalMatrix {
    fmpq_mat_t value;

    explicit FlintRationalMatrix(slong size) { fmpq_mat_init(value, size, size); }
    ~FlintRationalMatrix() { fmpq_mat_clear(value); }
    FlintRationalMatrix(const FlintRationalMatrix&) = delete;
    FlintRationalMatrix& operator=(const FlintRationalMatrix&) = delete;
};

void writeRational(fmpq_t output, const Rational& value) {
    if(fmpq_set_str(output, value.str().c_str(), 10) != 0)
        throw Error(4, "Could not transfer an exact field coefficient into FLINT.");
    fmpq_canonicalise(output);
}

Rational readRational(const fmpq_t value) {
    const std::unique_ptr<char, decltype(&flint_free)> digits(fmpq_get_str(nullptr, 10, value), &flint_free);
    const Rational exact(digits.get());
    checkCoefficient(exact);
    return exact;
}

Polynomial readPolynomial(const fmpq_poly_t value) {
    Polynomial result;
    const auto length = fmpq_poly_length(value);
    result.reserve(static_cast<std::size_t>(length));
    FlintRational coefficientValue;
    for(slong i = 0; i < length; ++i) {
        fmpq_poly_get_coeff_fmpq(coefficientValue.value, value, i);
        result.push_back(readRational(coefficientValue.value));
    }
    return result;
}

void writePolynomial(fmpq_poly_t output, const Polynomial& value) {
    fmpq_poly_zero(output);
    FlintRational scalar;
    for(std::size_t i = 0; i < value.size(); ++i) {
        writeRational(scalar.value, value[i]);
        fmpq_poly_set_coeff_fmpq(output, static_cast<slong>(i), scalar.value);
    }
}

struct FlintFactorization {
    fmpz_poly_t polynomial;
    fmpz_poly_factor_t factors;
    fmpz_t coefficient;

    FlintFactorization() {
        fmpz_poly_init(polynomial);
        fmpz_poly_factor_init(factors);
        fmpz_init(coefficient);
    }
    ~FlintFactorization() {
        fmpz_clear(coefficient);
        fmpz_poly_factor_clear(factors);
        fmpz_poly_clear(polynomial);
    }
    FlintFactorization(const FlintFactorization&) = delete;
    FlintFactorization& operator=(const FlintFactorization&) = delete;
};

void toIntegerModulus(ScalarContext& context, const Polynomial& polynomial, FlintFactorization& data) {
    constexpr auto modulusLimit = "Clearing denominators of the modulus exceeds the 256-bit coefficient limit.";
    Integer commonDenominator = 1;
    for (const auto& term : polynomial) {
        const Integer d = denominator(term);
        Integer a = commonDenominator, b = d;
        while (b != 0) {
            context.tick();
            Integer remainder = a % b;
            a = std::move(b);
            b = std::move(remainder);
        }
        commonDenominator = (commonDenominator / a) * d;
        checkBits(commonDenominator, maximumModulusBits, modulusLimit);
    }
    for (std::size_t i = 0; i < polynomial.size(); ++i) {
        const Integer integer = numerator(polynomial[i]) * (commonDenominator / denominator(polynomial[i]));
        checkBits(integer, maximumModulusBits, modulusLimit);
        if (fmpz_set_str(data.coefficient, integer.str().c_str(), 10) != 0)
            throw Error(4, "Could not transfer an exact modulus coefficient to FLINT.");
        fmpz_poly_set_coeff_fmpz(data.polynomial, static_cast<slong>(i), data.coefficient);
    }
}

void certifyIrreducibility(ScalarContext& context, const Polynomial& polynomial, FlintFactorization& data) {
    toIntegerModulus(context,polynomial,data);
    context.tick(polynomial.size() * polynomial.size());
    fmpz_poly_factor(data.factors, data.polynomial);
    context.tick();
    if (data.factors->num != 1 || data.factors->exp[0] != 1 ||
        fmpz_poly_degree(data.factors->p) != static_cast<slong>(polynomial.size() - 1))
        throw Error(1, "The modulus must be irreducible over the rational numbers.");
}

struct AlgebraicRoots {
    qqbar_ptr values;
    slong size;
    explicit AlgebraicRoots(slong count):values(_qqbar_vec_init(count)),size(count) {}
    ~AlgebraicRoots() { _qqbar_vec_clear(values,size); }
    AlgebraicRoots(const AlgebraicRoots&) = delete;
    AlgebraicRoots& operator=(const AlgebraicRoots&) = delete;
};

std::size_t identifyComplexEmbedding(ScalarContext& context,const fmpz_poly_t modulus,
                                     const std::array<Rational,4>& box) {
    if(box[0]>=box[1]||box[2]>=box[3])
        throw Error(1,"Complex isolating rectangle endpoints must be strictly increasing on both axes.");
    const auto count=fmpz_poly_degree(modulus);
    AlgebraicRoots roots(count),bounds(5);
    qqbar_i(bounds.values+4);
    fmpq_t rationalBoundary;
    fmpq_init(rationalBoundary);
    for(std::size_t i=0;i<box.size();++i) {
        if(fmpq_set_str(rationalBoundary,box[i].str().c_str(),10)!=0) {
            fmpq_clear(rationalBoundary);
            throw Error(4,"Could not transfer an exact complex rectangle endpoint to FLINT.");
        }
        qqbar_set_fmpq(bounds.values+i,rationalBoundary);
        if(i>=2)qqbar_mul(bounds.values+i,bounds.values+i,bounds.values+4);
    }
    fmpq_clear(rationalBoundary);
    context.tick(static_cast<std::size_t>(count*count)*64);
    qqbar_roots_fmpz_poly(roots.values,modulus,QQBAR_ROOTS_IRREDUCIBLE);
    std::size_t selected=0;
    for(slong i=0;i<count;++i) {
        context.tick(32);
        const auto root=roots.values+i;
        const int comparisons[]{qqbar_cmp_re(root,bounds.values),qqbar_cmp_re(bounds.values+1,root),
                                qqbar_cmp_im(root,bounds.values+2),qqbar_cmp_im(bounds.values+3,root)};
        if(std::any_of(std::begin(comparisons),std::end(comparisons),[](int x){return x<0;}))continue;
        if(std::any_of(std::begin(comparisons),std::end(comparisons),[](int x){return x==0;}))
            throw Error(1,"The boundary of the complex isolating rectangle contains a modulus root.");
        if(selected)throw Error(1,"The complex isolating rectangle contains more than one modulus root.");
        selected=static_cast<std::size_t>(i+1);
    }
    if(!selected||qqbar_is_real(roots.values+selected-1))
        throw Error(1,"The complex isolating rectangle must select one nonreal modulus root.");
    return selected;
}

class Field {
public:
    Field(ScalarContext& context, const Json& request, std::string generator)
        : context_(context), generator_(std::move(generator)) {
        const auto& values = request.at("modulus");
        if (!values.is_array() || values.size() < 3 || values.size() > maximumDegree + 1)
            throw Error(1, "Supply 3 to 33 exact rational modulus coefficients in ascending degree order.");
        for (const auto& value : values) modulus_.push_back(rational(context_, value));
        if (modulus_.back() == 0) throw Error(1, "The leading modulus coefficient must be nonzero.");
        const Rational leading = modulus_.back();
        for (auto& value : modulus_) {
            value /= leading;
            checkCoefficient(value);
        }
        FlintFactorization exactModulus;
        certifyIrreducibility(context_,modulus_,exactModulus);
        if(request.contains("complex_box")) {
            const auto& box=request.at("complex_box");
            if(request.contains("lower")||request.contains("upper")||!box.is_array()||box.size()!=4)
                throw Error(1,"Use a 2 by 2 complex isolating rectangle or a real isolating interval.");
            complexBox_.emplace();
            for(std::size_t i=0;i<4;++i) {
                (*complexBox_)[i]=rational(context_,box.at(i));
                checkBits(numerator((*complexBox_)[i]),maximumModulusBits,"Complex rectangle endpoints exceed 256 bits.");
                checkBits(denominator((*complexBox_)[i]),maximumModulusBits,"Complex rectangle endpoints exceed 256 bits.");
            }
            complexRoot_=identifyComplexEmbedding(context_,exactModulus.polynomial,*complexBox_);
        }
        if (request.contains("lower") != request.contains("upper"))
            throw Error(1, "An isolating interval needs both lower and upper exact rational endpoints.");
        if (request.contains("lower")) {
            lower_ = rational(context_, request.at("lower"));
            upper_ = rational(context_, request.at("upper"));
            prepareSturmSequence();
            if (*lower_ >= *upper_ || evaluate(modulus_, *lower_) == 0 ||
                evaluate(modulus_, *upper_) == 0 || variations(*lower_) - variations(*upper_) != 1)
                throw Error(1, "The open interval must contain exactly one real root of the modulus.");
        }
    }

    Number add(const Number& a, const Number& b) {
        return Number{sum(a.coefficients, b.coefficients)};
    }
    Number negate(const Number& a) {
        auto out = a.coefficients;
        for (auto& coefficient : out) coefficient = -coefficient;
        return Number{std::move(out)};
    }
    Number multiply(const Number& a, const Number& b) {
        return Number{divide(product(a.coefficients, b.coefficients), modulus_).second};
    }
    Number reciprocal(const Number& value) {
        if (value.coefficients.empty()) throw Error(2, "Division by zero in the algebraic coefficient field.");
        auto previous = modulus_, current = value.coefficients;
        Polynomial previousMultiplier, multiplier{1};
        while (!current.empty()) {
            auto [quotient, remainder] = divide(previous, current);
            auto nextMultiplier = product(quotient, multiplier);
            for (auto& term : nextMultiplier) term = -term;
            nextMultiplier = sum(previousMultiplier, nextMultiplier);
            previous = std::move(current);
            current = std::move(remainder);
            previousMultiplier = std::move(multiplier);
            multiplier = std::move(nextMultiplier);
        }
        if (previous.size() != 1)
            throw Error(4, "An algebraic field reciprocal produced a nonconstant greatest common divisor.");
        for (auto& term : previousMultiplier) {
            term /= previous.front();
            checkCoefficient(term);
        }
        Number result{divide(std::move(previousMultiplier), modulus_).second};
        if (multiply(value, result) != Number{1})
            throw Error(4, "The algebraic field reciprocal failed exact verification.");
        return result;
    }

    std::size_t degree() const { return modulus_.size() - 1; }
    const Polynomial& modulus() const { return modulus_; }
    bool hasEmbedding() const { return lower_.has_value() || complexBox_.has_value(); }
    int realSign(const Number& value) { return sign(value); }

    Number evaluateAt(const Polynomial& polynomial, const Number& value) {
        Number result;
        for(auto i = polynomial.rbegin(); i != polynomial.rend(); ++i)
            result = add(multiply(result, value), Number{Polynomial{*i}});
        return result;
    }

    void selectedRoot(qqbar_t output) {
        if(!hasEmbedding()) throw Error(1, "Select an isolated root of both field moduli.");
        FlintFactorization integerModulus;
        toIntegerModulus(context_, modulus_, integerModulus);
        const auto count = static_cast<slong>(degree());
        AlgebraicRoots roots(count);
        context_.tick(degree() * degree() * 64);
        qqbar_roots_fmpz_poly(roots.values, integerModulus.polynomial, QQBAR_ROOTS_IRREDUCIBLE);
        if(complexBox_) {
            qqbar_set(output, roots.values + complexRoot_ - 1);
            return;
        }
        AlgebraicRoots bounds(2);
        FlintRational bound;
        writeRational(bound.value, *lower_);
        qqbar_set_fmpq(bounds.values, bound.value);
        writeRational(bound.value, *upper_);
        qqbar_set_fmpq(bounds.values + 1, bound.value);
        for(slong i = 0; i < count; ++i) {
            context_.tick(32);
            const auto root = roots.values + i;
            if(qqbar_is_real(root) && qqbar_cmp_re(root, bounds.values) > 0 &&
               qqbar_cmp_re(root, bounds.values + 1) < 0) {
                qqbar_set(output, root);
                return;
            }
        }
        throw Error(4, "A Sturm-isolated real field root could not be recovered exactly.");
    }

    void verifyPowerCharacteristic(const Polynomial& characteristic, const Polynomial& minimal,
                                         const Number& value) {
        if(minimal.size() < 2 || minimal.back() != 1 || characteristic.size() != degree() + 1 ||
           characteristic.back() != 1 || degree() % (minimal.size() - 1) != 0 ||
           evaluateAt(minimal, value) != Number{})
            throw Error(4, "The exact field minimal polynomial failed its annihilation check.");
        const auto multiplicity = degree() / (minimal.size() - 1);
        Polynomial reconstructed{1};
        for(std::size_t i = 0; i < multiplicity; ++i) reconstructed = product(reconstructed, minimal);
        if(reconstructed != characteristic)
            throw Error(4, "The field characteristic polynomial is not the expected power of the minimal polynomial.");
    }

    std::string source(const Number& value) const {
        std::string result;
        for (std::size_t exponent = 0; exponent < value.coefficients.size(); ++exponent) {
            const auto& term = value.coefficients[exponent];
            if (term == 0) continue;
            if (!result.empty()) result += "+";
            result += "(" + term.str() + ")";
            if (exponent > 0) result += "*" + generator_;
            if (exponent > 1) result += "^" + std::to_string(exponent);
        }
        if (result.empty()) return "0";
        if (result.size() > maximumReportBytes - sourceBytes_)
            throw Error(7, "Algebraic field report entries exceed 4 MiB.");
        sourceBytes_ += result.size();
        return result;
    }

    Number read(const Json& graph, std::span<const FieldBinding> bindings = {}) {
        context_.tick();
        const auto& kind = graph.at("kind");
        if (kind == "rational") {
            const Rational value = Rational(Integer(graph.at("numerator").get<std::string>()))
                / Integer(graph.at("denominator").get<std::string>());
            checkCoefficient(value);
            return Number{Polynomial{value}};
        }
        if (kind == "symbol") {
            if(bindings.empty()&&graph.at("id")==generator_)return Number{Polynomial{0,1}};
            for(const auto& [name,value]:bindings)
                if(graph.at("id")==name)return value;
        }
        if (kind != "call")
            throw Error(1, "Algebraic field elements accept exact rational values and the declared generator.");
        const auto& name = graph.at("name");
        const auto& args = graph.at("args");
        if (name == "add" || name == "mul") {
            const bool isSum = name == "add";
            Number result{isSum ? 0 : 1};
            for (const auto& arg : args)
                result = isSum ? add(result, read(arg,bindings)) : multiply(result, read(arg,bindings));
            return result;
        }
        if (name == "pow" && args.size() == 2) {
            const auto exponent = read(args[1],bindings);
            auto power = coefficient(exponent.coefficients, 0);
            if (exponent.coefficients.size() > 1 || denominator(power) != 1 || abs(power) > 128)
                throw Error(1, "Algebraic field powers require integral exponents from -128 to 128.");
            auto value = read(args[0],bindings);
            int n = power.convert_to<int>();
            if (n < 0) {
                value = reciprocal(value);
                n = -n;
            }
            Number result{1};
            while (n > 0) {
                if (n % 2 != 0) result = multiply(result, value);
                n /= 2;
                if (n > 0) value = multiply(value, value);
            }
            return result;
        }
        throw Error(1, "Unsupported exact algebraic field operation: " + name.get<std::string>());
    }

    Json verifiedConditions() { return verifiedConditions(context_,{}); }

    Json verifiedConditions(ScalarContext& input,std::span<const FieldBinding> bindings,
                            qqbar_srcptr primitive=nullptr) {
        const auto exactSign=[&](const Number& value) {
            if(!primitive)return sign(value);
            FlintRationalPolynomial polynomial;
            writePolynomial(polynomial.value,value.coefficients);
            AlgebraicRoots evaluated(1);
            qqbar_evaluate_fmpq_poly(evaluated.values,polynomial.value,primitive);
            if(!qqbar_is_real(evaluated.values))
                throw Error(1,"An ordered field condition needs a real value at the selected roots.");
            return qqbar_sgn_re(evaluated.values);
        };
        auto result = Json::array();
        const auto conditions = input.conditions();
        for (const auto& condition : conditions) {
            const auto value = read(expressionGraph(input, condition.expression),bindings);
            const auto& relation = condition.relation;
            const bool valid = relation == "nonzero" ? value != Number{}
                : (relation == "positive" || relation == "branch") ? exactSign(value) > 0
                : relation == "nonnegative" ? exactSign(value) >= 0
                : throw Error(1, "Unsupported algebraic field domain condition: " + relation);
            if (!valid) throw Error(2, "An input domain condition fails in the declared algebraic field.");
            result.push_back({{"relation", relation}, {"expression", input.source(condition.expression)}});
        }
        return result;
    }

    Json metadata() const {
        auto coefficients = Json::array();
        for (const auto& value : modulus_) coefficients.push_back(value.str());
        Json result{{"coefficient_domain", "Q[a]/(f)"}, {"generator", generator_}, {"field_degree", degree()},
                    {"modulus", std::move(coefficients)}, {"irreducibility", "flint_exact_factorization"},
                    {"generator_embedding", lower_ ? "isolated_real" : complexBox_ ? "isolated_complex" : "formal"}};
        if (lower_) result["isolating_interval"] = Json::array({lower_->str(), upper_->str()});
        if(complexBox_) {
            auto rectangle=Json::array();
            for(const auto& endpoint:*complexBox_)rectangle.push_back(endpoint.str());
            result["isolating_rectangle"]=std::move(rectangle);
            result["complex_root_index"]=complexRoot_;
        }
        return result;
    }

private:
    ScalarContext& context_;
    std::string generator_;
    Polynomial modulus_;
    std::optional<Rational> lower_, upper_;
    std::optional<std::array<Rational,4>> complexBox_;
    std::size_t complexRoot_{};
    std::vector<Polynomial> sturm_;
    mutable std::size_t sourceBytes_{};

    Polynomial sum(const Polynomial& a, const Polynomial& b) {
        Polynomial out(std::max(a.size(), b.size()));
        for (std::size_t i = 0; i < out.size(); ++i) {
            context_.tick();
            out[i] = coefficient(a, i) + coefficient(b, i);
            checkCoefficient(out[i]);
        }
        trim(out);
        return out;
    }

    Polynomial product(const Polynomial& a, const Polynomial& b) {
        if (a.empty() || b.empty()) return {};
        Polynomial out(a.size() + b.size() - 1);
        for (std::size_t i = 0; i < a.size(); ++i) {
            for (std::size_t j = 0; j < b.size(); ++j) {
                context_.tick();
                out[i + j] += a[i] * b[j];
                checkCoefficient(out[i + j]);
            }
        }
        trim(out);
        return out;
    }

    std::pair<Polynomial, Polynomial> divide(Polynomial numerator, const Polynomial& denominator) {
        Polynomial quotient(numerator.size() >= denominator.size() ? numerator.size() - denominator.size() + 1 : 0);
        while (numerator.size() >= denominator.size()) {
            const auto shift = numerator.size() - denominator.size();
            quotient[shift] = numerator.back() / denominator.back();
            checkCoefficient(quotient[shift]);
            for (std::size_t i = 0; i < denominator.size(); ++i) {
                context_.tick();
                numerator[i + shift] -= quotient[shift] * denominator[i];
                checkCoefficient(numerator[i + shift]);
            }
            trim(numerator);
        }
        return {std::move(quotient), std::move(numerator)};
    }

    void prepareSturmSequence() {
        Polynomial derivative(degree());
        for (std::size_t i = 1; i < modulus_.size(); ++i) derivative[i - 1] = i * modulus_[i];
        sturm_ = {modulus_, std::move(derivative)};
        while (sturm_.back().size() > 1) {
            auto remainder = divide(sturm_[sturm_.size() - 2], sturm_.back()).second;
            if (remainder.empty())
                throw Error(4, "Irreducible algebraic modulus gave a repeated root in its Sturm sequence.");
            for (auto& term : remainder) term = -term;
            sturm_.push_back(std::move(remainder));
        }
    }

    Rational evaluate(const Polynomial& polynomial, const Rational& x) {
        Rational result{};
        for (auto i = polynomial.rbegin(); i != polynomial.rend(); ++i) {
            context_.tick();
            result = result * x + *i;
            checkCoefficient(result);
        }
        return result;
    }

    static int rationalSign(const Rational& value) { return (value > 0) - (value < 0); }

    int variations(const Rational& point) {
        int result = 0, previous = 0;
        for (const auto& polynomial : sturm_) {
            const int current = rationalSign(evaluate(polynomial, point));
            if (current == 0) continue;
            if (previous != 0 && current != previous) ++result;
            previous = current;
        }
        return result;
    }

    int intervalSign(const Polynomial& polynomial, const Rational& lower, const Rational& upper) {
        Rational left{}, right{};
        for (auto i = polynomial.rbegin(); i != polynomial.rend(); ++i) {
            context_.tick();
            const Rational candidates[]{left * lower, left * upper, right * lower, right * upper};
            const auto [minimum, maximum] = std::minmax_element(std::begin(candidates), std::end(candidates));
            left = *minimum + *i;
            right = *maximum + *i;
            checkCoefficient(left);
            checkCoefficient(right);
        }
        return left > 0 ? 1 : right < 0 ? -1 : 0;
    }

    int sign(const Number& value) {
        if (value.coefficients.size() < 2) return rationalSign(coefficient(value.coefficients, 0));
        if (!lower_) throw Error(1, "Certifying an ordered domain condition needs a real isolating interval.");
        Rational lower = *lower_, upper = *upper_;
        int lowerVariations = variations(lower);
        for (std::size_t iteration = 0; iteration <= 128; ++iteration) {
            if (const auto result = intervalSign(value.coefficients, lower, upper); result != 0) return result;
            const Rational midpoint = (lower + upper) / 2;
            const int midpointVariations = variations(midpoint);
            if (lowerVariations > midpointVariations) upper = midpoint;
            else {
                lower = midpoint;
                lowerVariations = midpointVariations;
            }
        }
        throw Error(7, "Algebraic field sign certification exceeds 128 interval bisections.");
    }
};

std::vector<Number> readEntries(ScalarContext& context, Field& field, const Json& entries,
                                std::span<const FieldBinding> bindings = {}) {
    if (!entries.is_array() || entries.empty() || entries.size() > maximumEntries)
        throw Error(1, "Supply between 1 and 256 exact algebraic field entries.");
    std::vector<Number> values;
    values.reserve(entries.size());
    for (const auto& input : entries) {
        const auto expression = input.is_string() ? context.parse(input.get_ref<const std::string&>())
            : input.is_number_integer() || input.is_number_unsigned() ? context.rational(input.dump())
            : throw Error(1, "Algebraic field entries must be exact expressions or integers.");
        values.push_back(field.read(expressionGraph(context, expression),bindings));
    }
    return values;
}

void appendCoefficientRow(ScalarContext& context, Json& entries, const Polynomial& polynomial,
                          std::size_t columns, std::size_t& bytes) {
    for (std::size_t i = 0; i < columns; ++i) {
        context.tick();
        auto text = coefficient(polynomial, i).str();
        bytes += text.size();
        if (bytes > maximumReportBytes) throw Error(7, "Algebraic field report entries exceed 4 MiB.");
        entries.push_back(std::move(text));
    }
}

Json algebraicInvariants(ScalarContext& context, Field& field, const std::vector<Number>& values) {
    auto report = field.metadata();
    report["verified_input_conditions"] = field.verifiedConditions();
    auto entries = Json::array(), minimalRows = Json::array(), characteristicRows = Json::array();
    std::size_t bytes = 0;
    const auto size = field.degree();
    FlintRationalMatrix multiplication(static_cast<slong>(size));
    FlintRational determinant;
    FlintRationalPolynomial characteristic, minimal;

    for (const auto& value : values) {
        Rational trace{};
        for (std::size_t column = 0; column < size; ++column) {
            Polynomial basis(column + 1);
            basis.back() = 1;
            const auto image = field.multiply(value, Number{std::move(basis)});
            trace += coefficient(image.coefficients, column);
            checkCoefficient(trace);
            for (std::size_t row = 0; row < size; ++row) {
                context.tick();
                writeRational(fmpq_mat_entry(multiplication.value, static_cast<slong>(row), static_cast<slong>(column)),
                              coefficient(image.coefficients, row));
            }
        }
        context.tick(size * size * size * 4);
        fmpq_mat_charpoly(characteristic.value, multiplication.value);
        context.tick(size * size * size * 4);
        fmpq_mat_minpoly(minimal.value, multiplication.value);
        context.tick(size * size * size);
        fmpq_mat_det(determinant.value, multiplication.value);
        const auto min = readPolynomial(minimal.value);
        const auto chi = readPolynomial(characteristic.value);
        const auto norm = readRational(determinant.value);
        field.verifyPowerCharacteristic(chi, min, value);
        if (chi[size - 1] != -trace || chi.front() != (size % 2 ? -norm : norm))
            throw Error(4, "Trace or norm disagrees with the exact multiplication characteristic polynomial.");
        appendCoefficientRow(context, entries, {trace, norm, Rational(min.size() - 1)}, 3, bytes);
        appendCoefficientRow(context, minimalRows, min, size + 1, bytes);
        appendCoefficientRow(context, characteristicRows, chi, size + 1, bytes);
    }
    report["entries"] = std::move(entries);
    report["rows"] = values.size();
    report["columns"] = 3;
    report["minimal_polynomials"] = {{"entries", std::move(minimalRows)}, {"rows", values.size()}, {"columns", size + 1}};
    report["characteristic_polynomials"] = {{"entries", std::move(characteristicRows)}, {"rows", values.size()}, {"columns", size + 1}};
    report["representation"] = "exact_field_trace_norm_and_minimal_degree";
    return report;
}

std::optional<Number> findFieldEmbedding(ScalarContext& context, Field& source, Field& target,
                                         ScalarContext& targetContext, const Json& targetRequest,
                                         Json& report) {
    if (source.hasEmbedding() != target.hasEmbedding())
        throw Error(1, "Select an isolated root for both fields or leave both generators formal.");
    const bool supplied = targetRequest.contains("image");
    const bool identity = !supplied && !source.hasEmbedding() && source.modulus()==target.modulus();
    if (!supplied && !source.hasEmbedding() && !identity)
        throw Error(1, "Supply a generator image to embed formal number fields with different moduli.");
    if (target.degree() % source.degree() != 0) {
        report["embedding_status"] = "degree_obstruction";
        report["diagnostic"] = "The source degree does not divide the target degree.";
        return {};
    }

    AlgebraicRoots selected(2);
    if (source.hasEmbedding()) {
        source.selectedRoot(selected.values);
        target.selectedRoot(selected.values + 1);
    }

    FlintRationalPolynomial imagePolynomial;
    Number image;
    if(identity) {
        image=Number{Polynomial{0,1}};
        writePolynomial(imagePolynomial.value,image.coefficients);
    } else if (supplied) {
        image = readEntries(targetContext, target, Json::array({targetRequest.at("image")})).front();
        if(!targetContext.conditions().empty())
            throw Error(1, "A supplied generator image must be an unconditional exact target-field expression.");
        writePolynomial(imagePolynomial.value, image.coefficients);
    } else {
        const auto degreeProduct=source.degree()*target.degree();
        if(degreeProduct<=maximumCompositumDegreeProduct) {
            context.tick(degreeProduct*degreeProduct*64);
            AlgebraicRoots sum(1);
            qqbar_add(sum.values,selected.values,selected.values+1);
            const auto sumDegree=static_cast<std::size_t>(qqbar_degree(sum.values));
            if(target.degree()%sumDegree!=0) {
                report["embedding_status"]="selected_roots_not_contained";
                report["embedding_method"]="exact_sum_degree_obstruction";
                report["sum_degree"]=sumDegree;
                report["diagnostic"]="The exact degree of the sum of the selected generators does not divide the target field degree.";
                return {};
            }
        }
        bool found = false;
        for (const slong precision : {128L, 256L, 512L, 1024L, 2048L}) {
            context.tick(target.degree() * target.degree() * static_cast<std::size_t>(precision));
            if (qqbar_express_in_field(imagePolynomial.value, selected.values + 1, selected.values,
                                       static_cast<slong>(maximumCoefficientBits), 0, precision)) {
                found = true;
                break;
            }
        }
        if (!found) {
            report["embedding_status"] = "unresolved";
            report["execution"] = "partial";
            report["evidence"] = report["verification"] = "unchecked";
            report["coverage"] = "unresolved_cases_remain";
            report["diagnostic"] = "No exact generator image was recovered within the search bound.";
            return {};
        }
        image = Number{readPolynomial(imagePolynomial.value)};
    }
    if (target.evaluateAt(source.modulus(), image) != Number{})
        throw Error(2, "The target image does not satisfy the source field modulus.");
    if (source.hasEmbedding()) {
        context.tick(target.degree() * target.degree() * 64);
        if (!qqbar_equal_fmpq_poly_val(selected.values, imagePolynomial.value, selected.values + 1))
            throw Error(2, "The target image does not match the selected source root.");
    }

    report["embedding_status"] = source.hasEmbedding() ? "selected_roots_verified" : "abstract_embedding_verified";
    report["embedding_method"] = supplied ? "supplied_image" :
        identity ? "identical_moduli" : "exactly_verified_relation";
    return image;
}

Json fieldImageRow(ScalarContext& context,const Field& target,const Number& image,std::size_t& bytes) {
    auto coefficients=Json::array();
    appendCoefficientRow(context,coefficients,image.coefficients,target.degree(),bytes);
    return {{"entries",std::move(coefficients)},{"rows",1},{"columns",target.degree()}};
}

Json algebraicEmbed(ScalarContext& context, Field& source, const Json& request,
                    const std::vector<Number>& values, std::string_view sourceGenerator) {
    const auto& targetRequest=request.at("target");
    const auto targetGenerator=targetRequest.at("generator").get<std::string>();
    if(targetGenerator==sourceGenerator)
        throw Error(1,"Use distinct symbols for the source and target field generators.");
    ScalarContext targetContext(false,[&](std::size_t units){context.tick(units);});
    targetContext.variable(targetGenerator);
    Field target(targetContext,targetRequest,targetGenerator);
    auto report=source.metadata();
    report["target_field"]=target.metadata();
    report["target_field_degree"]=target.degree();
    report["verified_input_conditions"]=source.verifiedConditions();
    report["representation"]="exact_number_field_embedding";
    if(const auto image=findFieldEmbedding(context,source,target,targetContext,targetRequest,report)) {
        auto entries=Json::array();
        std::size_t bytes=0;
        report["generator_image"]=fieldImageRow(context,target,*image,bytes);
        for(const auto& value:values)
            appendCoefficientRow(context,entries,target.evaluateAt(value.coefficients,*image).coefficients,
                                 target.degree(),bytes);
        report["entries"]=std::move(entries);
        report["rows"]=values.size();
        report["columns"]=target.degree();
    }
    return report;
}

#include "symbolic_algebraic_compositum.inc"
#include "symbolic_algebraic_table.inc"
#include "symbolic_polynomial_order.inc"
#include "symbolic_verified_groebner.inc"
#include "symbolic_extension_polynomial_ring.inc"
#include "symbolic_extension_ideal.inc"
#include "symbolic_algebraic_system_cases.inc"
#include "symbolic_algebraic_tensor_field.inc"

Json specializeAlgebraicRank(ScalarContext& context,Field& source,const Json& request,
                              std::string_view sourceGenerator) {
    const auto& descriptor=request.at("specialization_field");
    if(!request.contains("point"))
        throw Error(1,"A specialization field can be used only with an exact point.");
    if(!request.contains("lower")||!request.contains("upper")||!descriptor.is_object()||
       !descriptor.contains("generator")||!descriptor.at("generator").is_string()||
       !descriptor.contains("modulus")||!descriptor.contains("lower")||!descriptor.contains("upper"))
        throw Error(1,"Select real roots for both the source and the specialization fields.");
    const auto targetGenerator=descriptor.at("generator").get<std::string>();
    if(targetGenerator==sourceGenerator)
        throw Error(1,"Use separate symbols for the coefficient and specialization field generators.");

    ScalarContext targetContext(false,[&](std::size_t units){context.tick(units);});
    targetContext.variable(targetGenerator);
    Field target(targetContext,descriptor,targetGenerator);
    Json embedding=Json::object();
    const auto image=findFieldEmbedding(context,source,target,targetContext,descriptor,embedding);
    Json summary{{"source_field",source.metadata()},{"source_field_degree",source.degree()},
        {"specialization_field",target.metadata()},{"specialization_field_degree",target.degree()},
        {"specialization_embedding_status",embedding.at("embedding_status")}};
    if(!image) {
        summary["domain_status"]="embedding_unavailable";
        summary["execution"]=embedding.value("execution",std::string("completed"));
        summary["evidence"]=embedding.value("evidence",std::string("exact_identity_checked"));
        summary["verification"]=summary["evidence"];
        summary["coverage"]=embedding.value("coverage",std::string("complete_for_declared_scope"));
        summary["diagnostic"]=embedding.at("diagnostic");
        summary["specialization_embedding"]=std::move(embedding);
        return summary;
    }

    const std::array<FieldBinding,2> bindings{{{sourceGenerator,*image},
        {targetGenerator,Number{Polynomial{0,1}}}}};
    const std::span<const FieldBinding> pointBindings(bindings);
    auto result=algebraic_system_cases::RankCases(context,target,sourceGenerator,request,
                                                  pointBindings.first(1),pointBindings).run();
    std::size_t bytes=0;
    embedding["generator_image"]=fieldImageRow(context,target,*image,bytes);
    summary["specialization_embedding"]=std::move(embedding);
    result.update(summary);
    return result;
}

Json execute(ScalarContext& context, const Json& request, std::string_view action) {
    if (context.approximate() || context.complex())
        throw Error(1, "Algebraic coefficient fields require exact input in the declared generator.");
    const auto& variables = request.at("variables");
    if (!variables.is_array() || variables.size() != 1 || !variables.front().is_string())
        throw Error(1, "Declare exactly one algebraic field generator.");
    const auto generator = variables.front().get<std::string>();
    context.variable(generator);
    if(action=="field_ideal"&&request.contains("prime")) {
        polynomial_field::PrimeExtensionField field(context,request,generator);
        return polynomial_field::execute(context,field,request,generator);
    }
    Field field(context, request, generator);
    if(action=="field_ideal") {
        polynomial_field::AlgebraicCoefficients coefficients(field);
        return polynomial_field::execute(context,coefficients,request,generator);
    }
    if (action == "algebraic_system_cases") {
        if(request.contains("specialization_field"))
            return specializeAlgebraicRank(context,field,request,generator);
        return algebraic_system_cases::RankCases(context,field,generator,request).run();
    }
    if (action == "algebraic_table" || action == "algebraic_basis_change")
        return algebraicTable(context, field, request, action == "algebraic_basis_change");
    if (action == "algebraic_invariants" && request.at("entries").size() > 32)
        throw Error(1, "Supply at most 32 elements for exact algebraic field invariants.");
    std::vector<Number> values;
    if(action!="algebraic_compositum")values=readEntries(context,field,request.at("entries"));
    Json report;
    if(action=="algebraic_compositum") {
        report=algebraicCompositum(context,field,request,generator);
    } else if (action == "algebraic_embed") {
        report = algebraicEmbed(context, field, request, values, generator);
    } else if (action == "algebraic_invariants") {
        report = algebraicInvariants(context, field, values);
    } else if (action == "algebraic_tensor") {
        report = algebraic_tensor::execute(context,field,request,values);
    } else if (action == "algebraic_matrix") {
        report = field.metadata();
        const auto rows = request.at("matrix_rows").get<std::size_t>();
        const auto columns = request.at("matrix_columns").get<std::size_t>();
        if (rows < 1 || rows > 16 || columns < 1 || columns > 16 || values.size() != rows * columns)
            throw Error(1, "Algebraic field matrices support 1 to 16 rows and 1 to 16 columns.");
        CertifiedMatrix<Number> matrix(rows, columns);
        matrix.entries = std::move(values);
        std::optional<CertifiedMatrix<Number>> rhs;
        if (request.contains("rhs")) {
            auto rhsValues = readEntries(context, field, request.at("rhs"));
            if (rhsValues.size() != rows) throw Error(1, "The algebraic field right-hand side must match the matrix rows.");
            rhs.emplace(rows, 1);
            rhs->entries = std::move(rhsValues);
        }
        report["verified_input_conditions"] = field.verifiedConditions();
        report.update(quadratic_field::exactMatrixAnalysis(context, field, matrix, rhs));
        report["representation"] = "exact_matrix_decomposition";
        report["decomposition_format_version"] = 1;
    } else {
        report = field.metadata();
        report["verified_input_conditions"] = field.verifiedConditions();
        auto entries = Json::array();
        std::size_t coefficientBytes = 0;
        for (const auto& value : values)
            appendCoefficientRow(context, entries, value.coefficients, field.degree(), coefficientBytes);
        report["entries"] = std::move(entries);
        report["rows"] = values.size();
        report["columns"] = field.degree();
        report["representation"] = "algebraic_power_basis_coefficients";
    }
    report["conditions"] = Json::array();
    if (!report.contains("execution")) {
        report["execution"] = "completed";
        report["coverage"] = "complete_for_declared_scope";
        report["evidence"] = "exact_identity_checked";
        report["verification"] = "exact_identity_checked";
    }
    return report;
}

}
#endif

std::optional<nlohmann::json> executeAlgebraicField(ScalarContext& context, const nlohmann::json& request,
                                                   std::string_view action) {
    if (action != "algebraic_field" && action != "algebraic_matrix" && action != "algebraic_embed" &&
        action != "algebraic_invariants" && action != "algebraic_table" && action != "algebraic_basis_change" &&
        action != "algebraic_system_cases" && action != "algebraic_compositum" &&
        action != "algebraic_tensor" && action != "field_ideal") return {};
#ifdef PENTA_HAVE_FLINT
    return execute(context, request, action);
#else
    static_cast<void>(context);
    static_cast<void>(request);
    throw Error(1, "Algebraic coefficient fields require the native FLINT symbolic backend.");
#endif
}

}
