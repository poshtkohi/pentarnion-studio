#include "symbolic_core.hpp"
#include "symbolic_mp_matrix_functions.hpp"

#include "algebra/scalar_elementary.hpp"
#include "symbolic/advanced_operations.hpp"
#include <boost/math/special_functions/jacobi_elliptic.hpp>

#include <boost/multiprecision/cpp_int.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <limits>
#include <numeric>
#include <numbers>
#include <tuple>
#include <unordered_map>
#include <utility>
#ifdef PENTA_HAVE_MPFR
#include <mpfr.h>
#endif
#ifdef PENTA_HAVE_MPC
#include <mpc.h>
#endif

namespace penta::symbolic::core {
using Rational = boost::multiprecision::cpp_rational;
using Integer = boost::multiprecision::cpp_int;
enum class Kind { rational, approximate, point, variable, pi, imaginary, sum, product, power, function };

struct Node {
    Kind kind;
    std::string key;
    std::string name;
    std::vector<Expr> children;
    Rational value = 0;
    double approximation = 0;
    int exponent = 0;
    std::size_t depth = 1;
    bool exact = true;
    unsigned bits = 0;
    std::string significand{};
};

Error::Error(int number, std::string message) : std::runtime_error(std::move(message)), status(number) {}

namespace {
constexpr auto maxSource = 256 * 1024;
constexpr auto maxDepth = 256;
constexpr auto maxPower = 128;
constexpr auto maxRationalBits = 16384;
constexpr auto maxPowerLiteral = 16384;
constexpr auto maxDecimalScale = 4932;
constexpr auto maxNodes = 128 * 1024;
constexpr auto maxKeys = 96 * 1024 * 1024;
constexpr auto maxTerms = 8192u;

bool digit(char c) { return c >= '0' && c <= '9'; }
bool identifierStart(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
bool identifierPart(char c) { return identifierStart(c) || digit(c); }
bool identifier(std::string_view value) {
    return !value.empty() && value.size() <= 128 && identifierStart(value.front()) &&
        std::all_of(value.begin(), value.end(), identifierPart);
}
bool constant(const Expr& node, int value) { return node->kind == Kind::rational && node->value == value; }

void bound(const Rational& value) {
    Integer n = numerator(value);
    if (n < 0) n = -n;
    if ((n != 0 && boost::multiprecision::msb(n) >= maxRationalBits) || boost::multiprecision::msb(denominator(value)) >= maxRationalBits)
        throw Error(7, "Exact symbolic rational exceeds its 16384-bit coefficient limit.");
}

Rational decimal(std::string_view value) {
    if (value.empty() || value.size() > maxDecimalScale + 16) throw Error(1, "Invalid or oversized exact symbolic literal.");
    std::size_t at = 0;
    const bool negative = value[at] == '-';
    if (negative || value[at] == '+') ++at;
    Integer coefficient = 0;
    int digits = 0, fractional = 0;
    bool point = false;
    while (at < value.size() && (digit(value[at]) || value[at] == '.')) {
        const auto c = value[at++];
        if (c == '.') {
            if (point) throw Error(1, "Invalid exact decimal.");
            point = true;
        } else {
            coefficient *= 10;
            coefficient += c - '0';
            ++digits;
            if (point) ++fractional;
        }
    }
    if (!digits) throw Error(1, "Expected exact decimal digits.");
    int scale = 0;
    if (at < value.size() && (value[at] == 'e' || value[at] == 'E')) {
        ++at;
        const bool minus = at < value.size() && value[at] == '-';
        if (at < value.size() && (minus || value[at] == '+')) ++at;
        const auto begin = at;
        while (at < value.size() && digit(value[at])) {
            scale = 10 * scale + (value[at++] - '0');
            if (scale > maxDecimalScale) throw Error(7, "Exact decimal exponent exceeds 4932.");
        }
        if (at == begin) throw Error(1, "Expected scientific notation exponent digits.");
        if (minus) scale = -scale;
    }
    if (at != value.size()) throw Error(1, "Invalid exact decimal literal.");
    if (coefficient == 0) return 0;
    scale -= fractional;
    if (scale < -maxDecimalScale) throw Error(7, "Exact decimal denominator exceeds its coefficient limit.");
    Integer power = 1;
    for (int i = 0; i < std::abs(scale); ++i) power *= 10;
    if (negative) coefficient = -coefficient;
    Rational result(coefficient);
    if (scale < 0) result /= power;
    else result *= power;
    bound(result);
    return result;
}

std::string decimal64(double value) {
    std::array<char, 48> text{};
    const auto result = std::to_chars(text.data(), text.data()+text.size(), value, std::chars_format::general,
                                      std::numeric_limits<double>::max_digits10);
    if (result.ec != std::errc{}) throw Error(4, "Cannot serialize an approximate symbolic coefficient.");
    return {text.data(), result.ptr};
}

std::string bracketed(const std::vector<Expr>& values, std::string_view glue, std::string_view prefix, std::string_view suffix) {
    std::string key(prefix);
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i) key += glue;
        key += values[i]->key;
        if (key.size() > maxSource) throw Error(7, "Symbolic expression exceeds the source-size bound.");
    }
    key += suffix;
    return key;
}

Expr require(const Expr& expression) {
    if (!expression) throw Error(1, "Missing symbolic expression.");
    return expression;
}

std::pair<Integer, Integer> squarePart(const Integer& n) {
    const Integer root = sqrt(n);
    if (root * root == n) return {root, 1};
    if (n > 1000000000) return {1, n};
    unsigned rest = n.convert_to<unsigned>(), outside = 1;
    for (unsigned prime = 2; prime <= 97 && prime * prime <= rest; ++prime) {
        while (rest % (prime * prime) == 0) {
            rest /= prime * prime;
            outside *= prime;
        }
    }
    return {outside, rest};
}

#include "symbolic_assumptions.inc"

struct Depth {
    std::size_t& depth;
    explicit Depth(std::size_t& count) : depth(count) {
        if (++depth > maxDepth) throw Error(7, "Symbolic expression nesting exceeds 256.");
    }
    ~Depth() { --depth; }
};
}

struct ScalarContext::Impl {
    bool runtimePointOperators=false;
    bool isComplex;
    bool hasApproximation = false;
    std::function<void(std::size_t)> account;
    std::size_t used = 0, keyBytes = 0;
    std::unordered_map<std::string, Expr> pool;
    std::set<std::pair<std::string,std::string>> conditionKeys;
    std::map<std::string, unsigned> checkedSigns;
    std::map<std::string, AffineRestrictions, std::less<>> affineConditions;
    std::vector<Condition> conditions;

    unsigned allowedSigns(const Expr& expression) const {
        unsigned allowed = intrinsicSigns(expression, !isComplex);
        if (expression->kind == Kind::product && expression->children.size() == 2 &&
            expression->children.front()->kind == Kind::rational)
            allowed &= reflectedSigns(intrinsicSigns(expression->children.back(), !isComplex),
                                      expression->children.front()->value < 0);
        if (!checkedSigns.empty()) {
            const auto canonical = signExpression(expression);
            const auto saved = checkedSigns.find(canonical.key);
            if (saved != checkedSigns.end())
                allowed &= reflectedSigns(saved->second, canonical.reflected);
        }
        if (!affineConditions.empty()) {
            const auto affine = affineExpression(expression);
            if (affine) {
                const auto restrictions = affineConditions.find(affine->variable);
                if (restrictions != affineConditions.end()) allowed &= restrictions->second.signs(*affine);
            }
        }
        return allowed;
    }

    Expr intern(Node node) {
        if (const auto found = pool.find(node.key); found != pool.end()) return found->second;
        if (pool.size() >= maxNodes || node.key.size() > maxSource || node.key.size() > (maxKeys-keyBytes)/2)
            throw Error(7, "Symbolic expression storage allowance exceeded.");
        for (const auto& child : node.children) {
            node.depth = std::max(node.depth, child->depth+1);
            node.exact = node.exact && child->exact;
        }
        if (node.depth > maxDepth) throw Error(7, "Symbolic expression nesting exceeds 256.");
        auto result = std::make_shared<const Node>(std::move(node));
        keyBytes += 2 * result->key.size();
        pool.emplace(result->key, result);
        return result;
    }

    Expr number(Rational value) {
        bound(value);
        const Integer n = numerator(value), d = denominator(value);
        auto key = n.str();
        if (d != 1) key = '(' + key + '/' + d.str() + ')';
        else if (n < 0) key = '(' + key + ')';
        Node node{Kind::rational, std::move(key), {}, {}};
        node.value = std::move(value);
        return intern(std::move(node));
    }
};

ScalarContext::ScalarContext(bool complex, std::function<void(std::size_t)> work, bool approximateProvenance)
    : state_(std::make_unique<Impl>()) {
    state_->isComplex = complex;
    state_->hasApproximation = approximateProvenance;
    state_->account = std::move(work);
}
ScalarContext::~ScalarContext() = default;

void ScalarContext::tick(std::size_t units) {
    constexpr std::size_t limit = 8000000;
    if (units > limit-state_->used) throw Error(7, "Symbolic resource allowance exceeded.");
    state_->used += units;
    if (state_->account) state_->account(units);
}
bool ScalarContext::complex() const { return state_->isComplex; }
bool ScalarContext::approximate() const { return state_->hasApproximation; }
Expr ScalarContext::integer(int value) { tick(); return state_->number(value); }
Expr ScalarContext::rational(std::string_view value) {
    tick(1+value.size()/16);
    const auto slash = value.find('/');
    if (slash == std::string_view::npos) return state_->number(decimal(value));
    const auto divisor = decimal(value.substr(slash+1));
    if (divisor == 0) throw Error(2, "Exact symbolic denominator is zero.");
    return state_->number(decimal(value.substr(0, slash))/divisor);
}
Expr ScalarContext::approximate(double value) {
    tick();
    if (!std::isfinite(value)) throw Error(2, "Approximate symbolic coefficient must be finite.");
    state_->hasApproximation = true;
    Node node{Kind::approximate, "approx("+decimal64(value)+')', {}, {}};
    node.approximation = value;
    node.exact = false;
    return state_->intern(std::move(node));
}
Expr ScalarContext::pi() { tick(); return state_->intern({Kind::pi, "pi", "pi", {}}); }
Expr ScalarContext::variable(std::string_view id) {
    tick();
    if (!identifier(id) || id == "pi" || id == "I") throw Error(1, "Invalid symbolic identifier: "+std::string(id));
    return state_->intern({Kind::variable, std::string(id), std::string(id), {}});
}

Expr ScalarContext::powerUnchecked(const Expr& a, int exponent) {
    tick(); require(a);
    const int limit = a->kind == Kind::rational ? maxPowerLiteral : maxPower;
    if (exponent < -limit || exponent > limit) throw Error(7, "Integral power exceeds the applicable symbolic limit.");
    if (exponent == 0) return integer(1);
    if (exponent == 1) return a;
    if (a->kind == Kind::power) return powerUnchecked(a->children[0], a->exponent*exponent);
    if (a->kind == Kind::rational) {
        if (a->value == 0 && exponent < 0) throw Error(2, "Symbolic denominator is zero.");
        Rational result = 1, base = a->value;
        for (unsigned n = static_cast<unsigned>(std::abs(exponent)); n != 0; n /= 2) {
            if ((n & 1u) != 0u) { result *= base; bound(result); }
            if (n > 1) { base *= base; bound(base); }
        }
        if (exponent < 0) result = Rational(1)/result;
        return state_->number(std::move(result));
    }
    if (a->kind == Kind::imaginary) {
        const auto quadrant = (exponent%4+4)%4;
        if (quadrant == 0) return integer(1);
        if (quadrant == 2) return integer(-1);
        if (quadrant == 3) return neg(a);
        return a;
    }
    if (a->kind == Kind::function && a->name == "sqrt") {
        const auto& radicand=a->children[0];
        if(exponent%2==0)return powerUnchecked(radicand,exponent/2);
        if(radicand->kind==Kind::rational&&radicand->value>0)
            return mul(powerUnchecked(radicand,(exponent-1)/2),a);
    }
    if (!complex() && a->kind == Kind::function && a->name == "abs" && exponent%2 == 0)
        return powerUnchecked(a->children[0], exponent);
    if (a->kind == Kind::product) {
        auto result = integer(1);
        for (const auto& factor : a->children) result = mul(result, powerUnchecked(factor, exponent));
        return result;
    }
    Node node{Kind::power, '('+a->key+'^'+std::to_string(exponent)+')', {}, {a}};
    node.exponent = exponent;
    return state_->intern(std::move(node));
}

Expr ScalarContext::pow(const Expr& a, int exponent) {
    if (exponent < 0) condition("nonzero", a);
    return powerUnchecked(a, exponent);
}

Expr ScalarContext::mul(const Expr& a, const Expr& b) {
    tick(); require(a); require(b);
    if (constant(a, 0) || constant(b, 0)) return integer(0);
    if (constant(a, 1)) return b;
    if (constant(b, 1)) return a;
    Rational coefficient = 1;
    std::map<std::string, std::pair<Expr, int>> factors;
    auto insert = [&](const Expr& value) {
        tick();
        if (value->kind == Kind::rational) { coefficient *= value->value; bound(coefficient); return; }
        const auto& base = value->kind == Kind::power ? value->children[0] : value;
        auto [found, unused] = factors.try_emplace(base->key, base, 0);
        (void)unused;
        found->second.second += value->kind == Kind::power ? value->exponent : 1;
    };
    for (const auto& value : {a,b}) {
        if (value->kind == Kind::product) for (const auto& child : value->children) insert(child);
        else insert(value);
    }
    std::vector<Expr> terms;
    bool renamed = false;
    for (const auto& [id, f] : factors) {
        const auto& [base, exponent] = f;
        if (exponent == 0) continue;
        auto term = powerUnchecked(base, exponent);
        if (term->kind == Kind::rational) { coefficient *= term->value; bound(coefficient); }
        else {
            const auto& termBase = term->kind == Kind::power ? term->children[0] : term;
            renamed = renamed || termBase->key != id;
            terms.push_back(std::move(term));
        }
    }
    if (renamed) {
        auto result = state_->number(std::move(coefficient));
        for (const auto& term : terms) result = mul(result, term);
        return result;
    }
    if (coefficient != 1 || terms.empty()) terms.insert(terms.begin(), state_->number(std::move(coefficient)));
    if (terms.size() == 1) return terms[0];
    return state_->intern({Kind::product, bracketed(terms, "*", "(", ")"), {}, std::move(terms)});
}

Expr ScalarContext::div(const Expr& a, const Expr& b) { return mul(a, pow(b, -1)); }
Expr ScalarContext::neg(const Expr& a) { return mul(integer(-1), a); }
Expr ScalarContext::sub(const Expr& a, const Expr& b) { return add(a, neg(b)); }

Expr ScalarContext::add(const Expr& a, const Expr& b) {
    tick(); require(a); require(b);
    if (constant(a, 0)) return b;
    if (constant(b, 0)) return a;
    Rational total = 0;
    std::map<std::string, std::pair<Expr, Rational>> terms;
    auto insert = [&](const Expr& value) {
        tick();
        if (value->kind == Kind::rational) { total += value->value; bound(total); return; }
        Expr term = value;
        Rational coefficient = 1;
        if (value->kind == Kind::product && value->children[0]->kind == Kind::rational) {
            coefficient = value->children[0]->value;
            std::vector<Expr> rest(value->children.begin()+1, value->children.end());
            term = rest.size()==1 ? rest[0] : state_->intern({Kind::product, bracketed(rest,"*","(",")"),{},std::move(rest)});
        }
        auto [found, unused] = terms.try_emplace(term->key, term, Rational(0));
        (void)unused;
        found->second.second += coefficient;
        bound(found->second.second);
    };
    for (const auto& value : {a,b}) {
        if (value->kind == Kind::sum) for (const auto& child : value->children) insert(child);
        else insert(value);
    }
    if (terms.size() > maxTerms) throw Error(7, "Symbolic sum exceeds 8192 distinct terms.");
    std::vector<Expr> values;
    if (total != 0) values.push_back(state_->number(std::move(total)));
    for (const auto& [id, term] : terms) {
        (void)id;
        if (term.second != 0) values.push_back(mul(state_->number(term.second), term.first));
    }
    if (values.empty()) return integer(0);
    if (values.size() == 1) return values[0];
    return state_->intern({Kind::sum, bracketed(values, "+", "(", ")"), {}, std::move(values)});
}

std::optional<bool> ScalarContext::compareRealToZero(const Expr& expr,std::string_view relation) const {
    unsigned wanted = 0;
    if (relation == "eq") wanted = zeroSign;
    else if (relation == "ne") wanted = negativeSign | positiveSign;
    else if (relation == "lt") wanted = negativeSign;
    else if (relation == "le") wanted = negativeSign | zeroSign;
    else if (relation == "gt") wanted = positiveSign;
    else if (relation == "ge") wanted = positiveSign | zeroSign;
    else throw Error(1,"Unsupported real symbolic comparison.");
    if (complex() || approximate() || !exact(expr)) return {};
    auto possible = state_->allowedSigns(expr) & realSigns;
    if (const auto known = sign(expr); known)
        possible = *known < 0 ? negativeSign : *known > 0 ? positiveSign : zeroSign;
    if (!possible) return {};
    if ((possible & wanted) == 0) return false;
    if ((possible & ~wanted) == 0) return true;
    return {};
}

std::optional<int> ScalarContext::sign(const Expr& a) const {
    require(a);
    const auto allowed = state_->allowedSigns(a);
    if (allowed == negativeSign) return -1;
    if (allowed == zeroSign) return 0;
    if (allowed == positiveSign) return 1;
    if (complex()) return {};
    if (a->kind == Kind::function) {
        if (a->name == "exp" || a->name == "cosh") return 1;
        if (a->name == "sqrt" || a->name == "abs") {
            if (const auto amount = sign(a->children[0]); amount) return *amount == 0 ? 0 : 1;
            if ((state_->allowedSigns(a->children[0]) & zeroSign) == 0) return 1;
        }
    }
    if (a->kind == Kind::power) {
        const auto amount = sign(a->children[0]);
        if (amount) return *amount < 0 && a->exponent%2 == 0 ? 1 : *amount;
        if (a->exponent%2 == 0 && (state_->allowedSigns(a->children[0]) & zeroSign) == 0) return 1;
    }
    if (a->kind == Kind::product) {
        int value = 1;
        for (const auto& term : a->children) {
            const auto amount = sign(term);
            if (!amount) return {};
            value *= *amount;
        }
        return value;
    }
    if (a->kind == Kind::sum) {
        int direction = 0;
        bool mayBePositive = false;
        for (const auto& term : a->children) {
            const auto amount = sign(term);
            if (!amount) {
                const auto possible = state_->allowedSigns(term);
                if (possible && (possible & ~(positiveSign | zeroSign)) == 0) {
                    mayBePositive = true;
                    continue;
                }
                return {};
            }
            if (direction != 0 && *amount == -direction) return {};
            if (*amount != 0) direction = *amount;
        }
        if (mayBePositive && direction <= 0) return {};
        return direction;
    }
    return {};
}

const std::vector<Condition>& ScalarContext::conditions() const { return state_->conditions; }
void ScalarContext::clearConditions() {
    state_->conditionKeys.clear();
    state_->checkedSigns.clear();
    state_->affineConditions.clear();
    state_->conditions.clear();
}

void ScalarContext::condition(std::string_view relation, const Expr& expression) {
    tick(); require(expression);
    const auto contradiction = [&] {
        throw Error(2, "Contradictory symbolic conditions: " + expression->key +
            " cannot satisfy " + std::string(relation) + '.');
    };
    // Use the existing guard representation for all persisted values.
    if (relation == "negative" || relation == "nonpositive") {
        condition(relation == "negative" ? "positive" : "nonnegative", neg(expression));
        return;
    }
    if (relation == "zero") {
        if (const auto known = sign(expression); known && *known != 0) contradiction();
        if (!(state_->allowedSigns(expression) & zeroSign)) contradiction();
        condition("nonnegative", expression);
        condition("nonnegative", neg(expression));
        return;
    }

    const auto requested = guardSigns(relation);
    auto possible = state_->allowedSigns(expression);
    if (const auto known = sign(expression); known)
        possible &= *known < 0 ? negativeSign : *known > 0 ? positiveSign : zeroSign;
    if (!(possible & requested)) contradiction();
    if (!(possible & ~requested)) return;

    if (relation == "nonzero") {
        if (expression->kind == Kind::product) {
            for (const auto& factor : expression->children) condition("nonzero", factor);
            return;
        }
        if (expression->kind == Kind::power || (expression->kind == Kind::function &&
                (expression->name == "sqrt" || expression->name == "abs"))) {
            condition("nonzero", expression->children[0]);
            return;
        }
    }

    std::pair key{std::string(relation), expression->key};
    if (state_->conditionKeys.contains(key)) return;
    if (state_->conditions.size() >= 1024) throw Error(7, "Symbolic condition count exceeds 1024.");
    if (const auto affine = affineExpression(expression); affine) {
        auto& restrictions = state_->affineConditions[std::string(affine->variable)];
        if (!restrictions.restrict(*affine, requested, !complex())) contradiction();
    }
    auto canonical = signExpression(expression);
    const auto current = state_->checkedSigns.try_emplace(std::move(canonical.key), allSigns).first;
    current->second &= reflectedSigns(requested, canonical.reflected);
    state_->conditionKeys.insert(key);
    state_->conditions.push_back({std::move(key.first), expression});
}


void ScalarContext::allowRuntimePointOperators() { state_->runtimePointOperators=true; }

Expr ScalarContext::function(std::string_view name, const std::vector<Expr>& args) {
    tick();
    if(state_->runtimePointOperators&&
       (name=="mpadd"||name=="mpsub"||name=="mpmul"||name=="mpdiv"||name=="mppow")) {
        if(args.size()!=2)throw Error(1,"A multiple-precision arithmetic operator takes two arguments.");
        for(const auto& arg:args)require(arg);
        return state_->intern({Kind::function,bracketed(args,",",std::string(name)+"(",")"),std::string(name),args});
    }
    if (name=="caputo") {
        if (args.size()!=4)
            throw Error(1,"A formal Caputo derivative needs an expression, a time symbol, an order and a lower terminal.");
        for (const auto& arg:args) require(arg);
        const auto& time=args[1];
        const auto& alpha=args[2];
        const auto& lower=args[3];
        if (time->kind!=Kind::variable)
            throw Error(1,"A formal Caputo derivative needs a declared independent time symbol.");
        const auto closedReal=[](const Expr& node) {
            return node->kind==Kind::rational||node->kind==Kind::approximate||node->kind==Kind::point;
        };
        if(!closedReal(alpha)||!closedReal(lower))
            throw Error(1,"The Caputo order and lower terminal must be fixed real rational or stored numerical scalars.");
        const auto one=integer(1);
        const auto within=alpha->kind==Kind::rational ? alpha->value>0 && alpha->value<=1 :
            alpha->kind==Kind::approximate ? alpha->approximation>0 && alpha->approximation<=1 :
            comparePrecisionScalars(alpha,integer(0))>0 && comparePrecisionScalars(alpha,one)<=0;
        if(!within)throw Error(1,"The common Caputo order must satisfy 0 < alpha <= 1.");
        const auto varies=[&](const Expr& node){return symbols(node).contains(time->name);};
        const auto& value=args[0];
        if(!varies(value))return integer(0);
        const auto apply=[&](const Expr& operand){return function(name,{operand,time,alpha,lower});};
        if(value->kind==Kind::sum) {
            auto result=integer(0);
            for(const auto& child:value->children)result=add(result,apply(child));
            return result;
        }
        if(value->kind==Kind::product) {
            auto independent=one,dependent=one;
            for(const auto& factor:value->children) {
                if(varies(factor))dependent=mul(dependent,factor);
                else independent=mul(independent,factor);
            }
            if(!constant(independent,1))return mul(independent,apply(dependent));
        }
        return state_->intern({Kind::function,bracketed(args,",","caputo(",")"),"caputo",args});
    }
    if (name=="mpf") {
        if (args.size()!=3 || !std::all_of(args.begin(),args.end(),[](const Expr& entry){
                return entry && entry->kind==Kind::rational && denominator(entry->value)==1;
            }) || args[1]->value < -1000000 || args[1]->value > 1000000 ||
            args[2]->value < 2 || args[2]->value > 4096)
            throw Error(1,"Invalid stored multiple-precision coefficient.");
        return point(numerator(args[0]->value).str(),args[1]->value.convert_to<int>(),args[2]->value.convert_to<unsigned>());
    }
    const bool jacobi=symbolic::jacobiName(name);
    const bool binary = name=="atan2" || name=="hypot" || jacobi;
    const bool unary = algebra::scalar_math::hasRealUnary(name) || name=="approx" ||
        name=="conj" || name=="arg" || name=="realpart" || name=="imagpart";
    if (args.size() != (binary ? 2u : 1u) || (!binary && !unary))
        throw Error(1, "Unsupported scalar symbolic function or arity: "+std::string(name));
    for (const auto& arg : args) require(arg);
    const auto& a = args[0];
    if (name=="ln") name="log";
    if (name=="approx") {
        if (a->kind==Kind::approximate) return a;
        if (a->kind!=Kind::rational) throw Error(1, "Approximate scalar syntax takes a finite numeric literal.");
        return approximate(a->value.convert_to<double>());
    }
    if (complex() && name=="atan2")
        throw Error(1, "atan2 requires two real coordinates. Use arg for a complex value.");
    if (complex() && name=="hypot") throw Error(1, "hypot requires two real coordinates.");

    const auto zero = integer(0);
    const auto one = integer(1);
    if (jacobi) {
        if(complex())throw Error(1,"Jacobi functions accept real arguments and parameter m in [0,1].");
        const auto& m=args[1];
        if(constant(m,0))return name=="jacobidn"?one:function(name=="jacobisn"?"sin":"cos",{a});
        if(constant(m,1))return function(name=="jacobisn"?"tanh":"sech",{a});
        condition("nonnegative",m);
        condition("nonnegative",sub(one,m));
        if(constant(a,0))return name=="jacobisn"?zero:one;
        return state_->intern({Kind::function,bracketed(args,",",std::string(name)+'(',")"),std::string(name),args});
    }
    if (complex() && name=="conj") {
        if(a->kind==Kind::approximate||a->kind==Kind::point)return a;
        if(a->kind==Kind::imaginary)return neg(a);
        if(a->kind==Kind::function&&a->name=="conj")return a->children.front();
        if(a->kind==Kind::power)return pow(function(name,{a->children.front()}),a->exponent);
        if(a->kind==Kind::sum||a->kind==Kind::product) {
            const bool sum=a->kind==Kind::sum;
            auto result=integer(sum?0:1);
            for(const auto& child:a->children) {
                const auto conjugate=function(name,{child});
                result=sum?add(result,conjugate):mul(result,conjugate);
            }
            return result;
        }
    }
    if (!complex() || a->kind==Kind::rational || a->kind==Kind::pi) {
        if (name=="conj" || name=="realpart") return a;
        if (name=="imagpart") return zero;
        if (name=="arg") {
            if (const auto s=sign(a); s) return *s<0 ? pi() : zero;
        }
    }
    if (constant(a,0)) {
        if (name=="sin"||name=="tan"||name=="sinh"||name=="tanh"||name=="asin"||name=="atan"||
            name=="asinh"||name=="atanh"||name=="sqrt"||name=="cbrt"||name=="abs"||name=="sign"||
            name=="expm1"||name=="log1p"||name=="erf") return a;
        if (name=="cos"||name=="cosh"||name=="sec"||name=="sech"||name=="exp"||name=="erfc") return one;
        if (name=="acos"||name=="acot") return div(pi(),integer(2));
    }
    if (constant(a,1) && (name=="log"||name=="log2"||name=="log10"||name=="acosh"||name=="acos"||
        name=="asec"||name=="asech")) return zero;

    if (a->kind==Kind::rational &&
        (name=="floor"||name=="ceil"||name=="round"||name=="fix"||name=="trunc")) {
        const Integer n=numerator(a->value), d=denominator(a->value);
        Integer whole=n/d;
        const Integer remainder=n%d;
        if ((name=="floor"&&remainder<0)||(name=="round"&&-2*remainder>=d)) --whole;
        if ((name=="ceil"&&remainder>0)||(name=="round"&&2*remainder>=d)) ++whole;
        return state_->number(Rational(whole));
    }

    if (name=="sin"||name=="cos"||name=="tan"||name=="sec"||name=="csc"||name=="cot") {
        Rational periods=0;
        if (a->kind==Kind::pi) periods=1;
        else if (a->kind==Kind::product && a->children.size()==2 &&
                 a->children[0]->kind==Kind::rational && a->children[1]->kind==Kind::pi)
            periods=a->children[0]->value;
        const Rational steps=periods*12;
        if (periods!=0 && denominator(steps)==1) {
            const Integer remainder=numerator(steps)%24;
            const auto index=(remainder.convert_to<int>()+24)%24;
            const auto sine=[&](int step) -> Expr {
                step%=24;
                const bool negative=step>=12;
                step%=12;
                if (step>6) step=12-step;
                const auto half=[&](const Expr& n){ return div(n,integer(2)); };
                const auto root=[&](int n){ return function("sqrt",{integer(n)}); };
                Expr value;
                switch(step) {
                case 0: value=zero; break;
                case 1: value=div(sub(root(6),root(2)),integer(4)); break;
                case 2: value=half(one); break;
                case 3: value=half(root(2)); break;
                case 4: value=half(root(3)); break;
                case 5: value=div(add(root(6),root(2)),integer(4)); break;
                default: value=one; break;
                }
                return negative ? neg(value) : value;
            };
            const auto s=sine(index), c=sine(index+6);
            if (name=="sin") return s;
            if (name=="cos") return c;
            if (name=="tan") return div(s,c);
            if (name=="sec") return pow(c,-1);
            if (name=="csc") return pow(s,-1);
            return div(c,s);
        }
    }
    if (name=="sqrt") {
        if (a->kind == Kind::rational) {
            if (a->value < 0) {
                if (!complex()) throw Error(2, "Real symbolic square roots require a nonnegative radicand.");
                return mul(state_->intern({Kind::imaginary, "I", "I", {}}), function("sqrt",{neg(a)}));
            }
            const auto [no, ni] = squarePart(numerator(a->value));
            const auto [do_, di] = squarePart(denominator(a->value));
            const Rational outside=Rational(no)/(do_*di);
            const auto remaining = state_->number(Rational(ni*di));
            if (constant(remaining,1)) return state_->number(outside);
            auto radical = state_->intern({Kind::function, "sqrt("+remaining->key+')', "sqrt", {remaining}});
            return mul(state_->number(outside), radical);
        }
        if (a->kind == Kind::power && a->exponent == 2 &&
            !(state_->allowedSigns(a->children[0]) & nonrealSign))
            return function("abs", {a->children[0]});
        if (!complex()) condition("nonnegative", a);
    }
    if(name=="abs"&&a->kind==Kind::imaginary)return one;
    if (name=="abs") {
        if (const auto s = sign(a); s) return *s < 0 ? neg(a) : a;
        const auto allowed = state_->allowedSigns(a);
        if (allowed && !(allowed & ~(positiveSign | zeroSign))) return a;
        if (allowed && !(allowed & ~(negativeSign | zeroSign))) return neg(a);
    }
    if (name=="sign") {
        if (const auto s = sign(a); s) return integer(*s);
    }
    if (name=="log"||name=="log2"||name=="log10") condition(complex()?"nonzero":"positive",a);
    if (name=="log1p") condition(complex()?"nonzero":"positive",add(one,a));
    if (name=="tan"||name=="sec") condition("nonzero",function("cos",{a}));
    if (name=="cot"||name=="csc") condition("nonzero",function("sin",{a}));
    if (name=="coth"||name=="csch") condition("nonzero",function("sinh",{a}));
    if (complex()&&(name=="tanh"||name=="sech")) condition("nonzero",function("cosh",{a}));
    if (!complex() && (name=="asin"||name=="acos")) {
        condition("nonnegative",add(integer(1),a));
        condition("nonnegative",sub(integer(1),a));
    }
    if (!complex() && name=="acosh") condition("nonnegative",sub(a,integer(1)));
    if (!complex() && name=="atanh") {
        condition("positive",add(integer(1),a));
        condition("positive",sub(integer(1),a));
    }
    if (name=="asec"||name=="acsc"||name=="asech"||name=="acsch"||name=="acoth")
        condition("nonzero",a);
    if (!complex()) {
        if (name=="asec"||name=="acsc") condition("nonnegative",sub(pow(a,2),one));
        if (name=="asech") {
            condition("positive",a);
            condition("nonnegative",sub(one,a));
        }
        if (name=="acoth") condition("positive",sub(pow(a,2),one));
    }
    if (name=="atan2") condition("nonzero",add(pow(a,2),pow(args[1],2)));
    return state_->intern({Kind::function, bracketed(args, ",", std::string(name)+'(', ")"), std::string(name), args});
}

namespace {
class Parser {
public:
    Parser(ScalarContext& context, std::string_view text) : context_(context), text_(text) {}
    Expr parse() {
        auto value = sum();
        skip();
        if (at_ != text_.size()) fail("Unexpected character");
        return value;
    }
private:
    ScalarContext& context_;
    std::string_view text_;
    std::size_t at_ = 0, depth_ = 0;
    [[noreturn]] void fail(std::string_view problem) const {
        throw Error(1, std::string(problem)+" at symbolic byte "+std::to_string(at_+1)+'.');
    }
    void skip() { while (at_ < text_.size() && (text_[at_]==' ' || text_[at_]=='\r' || text_[at_]=='\n' || text_[at_]=='\t')) ++at_; }
    bool take(char c) {
        skip();
        if (at_ >= text_.size() || text_[at_] != c) return false;
        ++at_;
        return true;
    }
    Expr sum() {
        auto a = product();
        for (;;) {
            if (take('+')) a = context_.add(a,product());
            else if (take('-')) a = context_.sub(a,product());
            else return a;
        }
    }
    Expr product() {
        auto a = unary();
        for (;;) {
            if (take('*')) a = context_.mul(a,unary());
            else if (take('/')) a = context_.div(a,unary());
            else return a;
        }
    }
    Expr unary() {
        Depth level(depth_);
        context_.tick();
        if (take('+')) return unary();
        if (take('-')) return context_.neg(unary());
        auto a = atom();
        if (!take('^')) return a;
        const bool bracket = take('(');
        const bool negative = take('-');
        if (!negative) take('+');
        skip();
        const auto begin = at_;
        int exponent = 0;
        while (at_ < text_.size() && digit(text_[at_])) {
            exponent = 10*exponent+(text_[at_++]-'0');
            if (exponent > maxPowerLiteral) fail("Symbolic integral power exceeds 16384");
        }
        if (begin == at_ || (bracket && !take(')'))) fail("Expected a literal integer power");
        return context_.pow(a,negative?-exponent:exponent);
    }
    Expr atom() {
        if (take('(')) {
            auto value = sum();
            if (!take(')')) fail("Unclosed symbolic group");
            return value;
        }
        if (at_ == text_.size()) fail("Expected symbolic operand");
        const auto begin = at_;
        if (identifierStart(text_[at_])) {
            do { ++at_; } while (at_ < text_.size() && identifierPart(text_[at_]));
            const auto id = text_.substr(begin,at_-begin);
            if (!take('(')) {
                if (id=="pi") return context_.pi();
                if (id=="I" && context_.complex()) return context_.function("sqrt",{context_.integer(-1)});
                return context_.variable(id);
            }
            std::vector<Expr> arguments;
            do {
                if (arguments.size()>=(id=="caputo"?4u:id=="mpf"?3u:2u)) fail("Unsupported symbolic function arity");
                arguments.push_back(sum());
            } while (take(','));
            if (!take(')')) fail("Unclosed symbolic function");
            return context_.function(id,arguments);
        }
        while (at_ < text_.size() && (digit(text_[at_]) || text_[at_]=='.')) ++at_;
        if (at_>begin && at_<text_.size() && (text_[at_]=='e' || text_[at_]=='E')) {
            ++at_;
            if (at_<text_.size() && (text_[at_]=='-' || text_[at_]=='+')) ++at_;
            while (at_<text_.size() && digit(text_[at_])) ++at_;
        }
        if (at_==begin) fail("Expected a numeric literal or symbolic identifier");
        return context_.rational(text_.substr(begin,at_-begin));
    }
};
}

Expr ScalarContext::parse(std::string_view value) {
    if (value.empty() || value.size()>maxSource) throw Error(7, "Invalid symbolic expression size.");
    return Parser(*this,value).parse();
}

bool ScalarContext::isZero(const Expr& a) const { return constant(require(a), 0); }
bool ScalarContext::equal(const Expr& a, const Expr& b) const { return require(a)->key == require(b)->key; }
int ScalarContext::compareExactRationals(const Expr& a,const Expr& b) const {
    if(require(a)->kind!=Kind::rational||require(b)->kind!=Kind::rational)
        throw Error(1,"An exact comparison needs two rational values.");
    return a->value.compare(b->value);
}
bool ScalarContext::exact(const Expr& value) const { return require(value)->exact; }

std::set<std::string> ScalarContext::symbols(const Expr& value) const {
    std::set<std::string> result;
    std::set<const Node*> visited;
    std::function<void(const Expr&)> scan = [&](const Expr& node) {
        if (!visited.insert(node.get()).second) return;
        if (node->kind==Kind::variable) result.insert(node->name);
        for (const auto& child : node->children) scan(child);
    };
    scan(require(value));
    return result;
}

Expr ScalarContext::substitute(const Expr& expression, const Substitutions& replacements) {
    std::unordered_map<const Node*,Expr> memo;
    std::function<Expr(const Expr&)> visit = [&](const Expr& node) -> Expr {
        tick();
        if (const auto known=memo.find(node.get()); known!=memo.end()) return known->second;
        Expr value = node;
        if (node->kind==Kind::variable) {
            if (const auto found=replacements.find(node->name); found!=replacements.end()) value=require(found->second);
        } else if (!node->children.empty()) {
            std::vector<Expr> children;
            for (const auto& child : node->children) children.push_back(visit(child));
            if (node->kind==Kind::power) value=pow(children[0],node->exponent);
            else if (node->kind==Kind::function) value=function(node->name,children);
            else {
                value=children[0];
                for (std::size_t i=1;i<children.size();++i) value=node->kind==Kind::sum?add(value,children[i]):mul(value,children[i]);
            }
        }
        return memo.emplace(node.get(),value).first->second;
    };
    return visit(require(expression));
}

Expr ScalarContext::diff(const Expr& expression, std::string_view coordinate) {
    if (!identifier(coordinate)) throw Error(1, "Differentiation needs the identity of a scalar coordinate.");
    std::unordered_map<const Node*,Expr> memo;
    std::function<Expr(const Expr&)> derivative = [&](const Expr& node) -> Expr {
        tick();
        if (const auto known=memo.find(node.get());known!=memo.end()) return known->second;
        auto result=integer(0);
        if (node->kind==Kind::variable) result=integer(node->name==coordinate ? 1 : 0);
        else if (node->kind==Kind::sum) {
            for (const auto& child:node->children) result=add(result,derivative(child));
        } else if (node->kind==Kind::product) {
            for (std::size_t i=0;i<node->children.size();++i) {
                auto term=derivative(node->children[i]);
                if (!isZero(term)) {
                    for (std::size_t j=0;j<node->children.size();++j) if(i!=j) term=mul(term,node->children[j]);
                    result=add(result,term);
                }
            }
        } else if (node->kind==Kind::power) {
            const auto d=derivative(node->children[0]);
            if (!isZero(d)) result=mul(mul(integer(node->exponent),pow(node->children[0],node->exponent-1)),d);
        } else if (node->kind==Kind::function) {
            const auto& a=node->children[0];
            const auto da=derivative(a);
            const auto& name=node->name;
            if (name=="caputo") {
                if(symbols(node).contains(std::string(coordinate)))
                    throw Error(1,"An ordinary derivative of a formal Caputo operator needs an additional mathematical rule.");
            } else if (name=="atan2") {
                const auto& b=node->children[1];
                const auto db=derivative(b);
                if (!isZero(da) || !isZero(db)) {
                    condition("positive",add(pi(),node));
                    condition("positive",sub(pi(),node));
                    result=div(sub(mul(b,da),mul(a,db)),add(pow(a,2),pow(b,2)));
                }
            } else if (name=="hypot") {
                const auto& b=node->children[1];
                const auto db=derivative(b);
                if (!isZero(da) || !isZero(db))
                    result=div(add(mul(a,da),mul(b,db)),node);
            } else if(symbolic::jacobiName(name)) {
                const auto& m=node->children[1];
                if(!isZero(derivative(m)))
                    throw Error(1,"Jacobi parameter derivatives are outside the native argument-derivative domain.");
                if(!isZero(da)) {
                    const auto func=[&](std::string_view key){return function(key,{a,m});};
                    const auto factor=name=="jacobisn"?mul(func("jacobicn"),func("jacobidn")):
                        name=="jacobicn"?neg(mul(func("jacobisn"),func("jacobidn"))):
                        neg(mul(m,mul(func("jacobisn"),func("jacobicn"))));
                    result=mul(factor,da);
                }
            } else if (!isZero(da)) {
                const auto one=integer(1);
                const auto square=[&]{return pow(a,2);};
                const auto root=[&](const Expr& x){return function("sqrt",{x});};
                Expr factor;
                if (name=="sin") factor=function("cos",{a});
                else if (name=="cos") factor=neg(function("sin",{a}));
                else if (name=="tan") factor=pow(function("cos",{a}),-2);
                else if (name=="sec") factor=mul(node,function("tan",{a}));
                else if (name=="csc") factor=neg(mul(node,function("cot",{a})));
                else if (name=="cot") factor=neg(pow(function("csc",{a}),2));
                else if (name=="exp") factor=node;
                else if (name=="expm1") factor=function("exp",{a});
                else if (name=="log"||name=="log10"||name=="log2"||name=="log1p") {
                    const auto input=name=="log1p"?add(one,a):a;
                    if (complex()) condition("branch",input);
                    factor=pow(input,-1);
                    if (name=="log10"||name=="log2")
                        factor=div(factor,function("log",{integer(name=="log10"?10:2)}));
                } else if (name=="sinh") factor=function("cosh",{a});
                else if (name=="cosh") factor=function("sinh",{a});
                else if (name=="tanh") factor=pow(function("cosh",{a}),-2);
                else if (name=="sech") factor=neg(mul(node,function("tanh",{a})));
                else if (name=="csch") factor=neg(mul(node,function("coth",{a})));
                else if (name=="coth") factor=neg(pow(function("csch",{a}),2));
                else if (name=="sqrt"||name=="cbrt") {
                    if (complex()) condition("branch",a);
                    factor=name=="sqrt"?pow(mul(integer(2),node),-1):
                        pow(mul(integer(3),pow(node,2)),-1);
                } else if (name=="asin"||name=="acos"||name=="atanh") {
                    if (complex()) {
                        const auto left=add(one,a), right=sub(one,a);
                        condition("branch",left);
                        condition("branch",right);
                        factor=pow(name=="atanh"?mul(left,right):mul(root(left),root(right)),-1);
                    } else {
                        const auto difference=sub(one,square());
                        factor=pow(name=="atanh"?difference:root(difference),-1);
                    }
                    if (name=="acos") factor=neg(factor);
                } else if (name=="atan"||name=="asinh") {
                    if (complex()) {
                        const auto imaginary=state_->intern({Kind::imaginary, "I", "I", {}});
                        const auto rotated=mul(imaginary,a);
                        const auto left=add(one,rotated), right=sub(one,rotated);
                        condition("branch",left);
                        condition("branch",right);
                        factor=pow(name=="atan"?mul(left,right):mul(root(left),root(right)),-1);
                    } else {
                        const auto sum=add(one,square());
                        factor=pow(name=="atan"?sum:root(sum),-1);
                    }
                } else if (name=="acosh") {
                    const auto left=sub(a,one), right=add(a,one);
                    if (complex()) {
                        condition("branch",left);
                        condition("branch",right);
                    }
                    factor=pow(mul(root(left),root(right)),-1);
                } else if (name=="acot"&&!complex()) {
                    condition("nonzero",a);
                    factor=neg(pow(add(one,square()),-1));
                } else if (name=="asec"||name=="acsc"||name=="acot"||name=="asech"||
                           name=="acsch"||name=="acoth") {
                    // Differentiate the inverse of the reciprocal with its branch conditions.
                    const auto inverse=name=="asec"?"acos":name=="acsc"?"asin":name=="acot"?"atan":
                        name=="asech"?"acosh":name=="acsch"?"asinh":"atanh";
                    return derivative(function(inverse,{pow(a,-1)}));
                } else if (name=="erf"||name=="erfc") {
                    factor=div(mul(integer(2),function("exp",{neg(square())})),root(pi()));
                    if (name=="erfc") factor=neg(factor);
                } else if (name=="abs" && !complex()) {
                    condition("nonzero",a);
                    factor=function("sign",{a});
                } else throw Error(1,"No classical differentiation rule for symbolic "+name+'.');
                result=mul(factor,da);
            }
        }
        return memo.emplace(node.get(),result).first->second;
    };
    return derivative(require(expression));
}

Expr ScalarContext::expandImpl(const Expr& expression, std::size_t depth, bool trig) {
    tick();
    if (depth>maxDepth) throw Error(7,"Symbolic expansion nesting exceeds 256.");
    const auto combine = [&](const Expr& a,const Expr& b) {
        const auto left=a->kind==Kind::sum?a->children:std::vector<Expr>{a};
        const auto right=b->kind==Kind::sum?b->children:std::vector<Expr>{b};
        if (left.size()*right.size()>maxTerms) throw Error(7,"Symbolic distribution exceeds 8192 term products.");
        auto result=integer(0);
        for (const auto& i:left) for (const auto& j:right) result=add(result,mul(i,j));
        return result;
    };
    if (expression->kind==Kind::sum || expression->kind==Kind::product) {
        auto result=integer(expression->kind==Kind::sum?0:1);
        for (const auto& child:expression->children) {
            auto term=expandImpl(child,depth+1,trig);
            result=expression->kind==Kind::sum ? add(result,term):combine(result,term);
        }
        return result;
    }
    if (expression->kind==Kind::power) {
        auto base=expandImpl(expression->children[0],depth+1,trig);
        auto n=expression->exponent;
        if (trig && n>=2 && base->kind==Kind::function && base->name=="cos") {
            auto identity=sub(integer(1),pow(function("sin",base->children),2));
            auto result=integer(1);
            while (n>=2) { result=combine(result,identity); n-=2; }
            return n==1?combine(result,base):result;
        }
        if (n>1 && base->kind==Kind::sum) {
            auto result=integer(1);
            for (int i=0;i<n;++i) result=combine(result,base);
            return result;
        }
        return powerUnchecked(base,n);
    }
    return expression;
}

Expr ScalarContext::expand(const Expr& a) { return expandImpl(require(a),0,false); }
Expr ScalarContext::simplify(const Expr& a) {
    const auto expanded = expand(a);
    const auto trig = expandImpl(expanded,0,true);
    return trig->key.size()<expanded->key.size() ? trig : expanded;
}

Expr ScalarContext::factor(const Expr& expression, bool* changed) {
    auto a=expand(expression);
    if (changed) *changed=false;
    if (a->kind!=Kind::sum || a->children.size()<2) return a;
    std::map<std::string,std::pair<Expr,int>> common;
    Rational content=0;
    for (std::size_t n=0;n<a->children.size();++n) {
        const auto& term=a->children[n];
        const auto parts=term->kind==Kind::product ? term->children:std::vector<Expr>{term};
        std::map<std::string,std::pair<Expr,int>> local;
        Rational coefficient=1;
        for (const auto& part:parts) {
            tick();
            if(part->kind==Kind::rational) coefficient=part->value;
            else if (part->kind==Kind::variable) local.emplace(part->key,std::pair{part,1});
            else if (part->kind==Kind::power && part->children[0]->kind==Kind::variable && part->exponent>0)
                local.emplace(part->children[0]->key,std::pair{part->children[0],part->exponent});
            else return a;
        }
        if(coefficient<0) coefficient=-coefficient;
        if (content==0) content=coefficient;
        else content=Rational(gcd(numerator(content),numerator(coefficient))) /
                         lcm(denominator(content),denominator(coefficient));
        if (n==0) common=std::move(local);
        else for (auto i=common.begin();i!=common.end();) {
            const auto match=local.find(i->first);
            if (match==local.end()) i=common.erase(i);
            else { i->second.second=std::min(i->second.second,match->second.second); ++i; }
        }
    }
    auto outside=state_->number(content);
    for (const auto& [name,value]:common) { (void)name; outside=mul(outside,powerUnchecked(value.first,value.second)); }
    if (constant(outside,1)) return a;
    auto rest=integer(0);
    const auto inverse=powerUnchecked(outside,-1);
    // This is coefficient and monomial extraction from a polynomial, not division
    // of the represented function; zeros of the common factor remain in its domain.
    for (const auto& child:a->children) rest=add(rest,mul(inverse,child));
    if (changed) *changed=true;
    return mul(outside,rest);
}

Expr ScalarContext::collect(const Expr& expression, const std::vector<std::string>& variables) {
    auto expanded=expand(expression);
    if (expanded->kind!=Kind::sum || variables.empty()) return expanded;
    std::set<std::string> selected;
    for (const auto& name:variables) if(!identifier(name)||!selected.insert(name).second)
        throw Error(1,"Collection requires distinct symbolic coordinate identifiers.");
    std::map<std::string,std::pair<Expr,Expr>> buckets;
    for (const auto& term:expanded->children) {
        auto monomial=integer(1), coefficient=integer(1);
        const auto factors=term->kind==Kind::product?term->children:std::vector<Expr>{term};
        for (const auto& item:factors) {
            tick();
            const auto base=item->kind==Kind::power?item->children[0]:item;
            if(base->kind==Kind::variable && selected.contains(base->name) &&
               (item->kind!=Kind::power||item->exponent>=0)) monomial=mul(monomial,item);
            else {
                for(const auto& id:symbols(item)) if(selected.contains(id)) return expanded;
                coefficient=mul(coefficient,item);
            }
        }
        const auto [it, inserted]=buckets.try_emplace(monomial->key,monomial,coefficient);
        if(!inserted) it->second.second=add(it->second.second,coefficient);
    }
    auto sum=integer(0);
    for (const auto& [key,entry]:buckets) { (void)key; sum=add(sum,mul(entry.first,entry.second)); }
    return sum;
}

namespace {
void matrixSize(const Matrix& a, std::size_t rows, std::size_t columns) {
    if (a.size()!=rows || rows==0 || columns==0 || rows>16 || columns>16 ||
        std::any_of(a.begin(),a.end(),[&](const auto& row){return row.size()!=columns;}))
        throw Error(1,"Symbolic matrices require consistent dimensions in 1..16.");
}
std::size_t selectPivot(ScalarContext& c, Matrix& a, std::size_t column) {
    std::size_t maybe=a.size();
    for(std::size_t i=column;i<a.size();++i) {
        a[i][column]=c.simplify(a[i][column]);
        if (const auto known=c.sign(a[i][column]);known && *known!=0) return i;
        if (!c.isZero(a[i][column]) && maybe==a.size()) maybe=i;
    }
    return maybe;
}
}

Matrix ScalarContext::linearSolve(Matrix a, Matrix rhs) {
    const auto n=a.size(), columns=rhs.empty()?0:rhs.front().size();
    matrixSize(a,n,n); matrixSize(rhs,n,columns);
    for (std::size_t i=0;i<n;++i) {
        const auto pivot=selectPivot(*this,a,i);
        if(pivot==n) throw Error(2,"Symbolic matrix has no nonzero pivot in column "+std::to_string(i+1)+'.');
        std::swap(a[pivot],a[i]); std::swap(rhs[pivot],rhs[i]);
        const auto diagonal=a[i][i];
        condition("nonzero",diagonal);
        for (std::size_t row=i+1;row<n;++row) {
            if (isZero(a[row][i])) continue;
            const auto weight=div(a[row][i],diagonal);
            a[row][i]=integer(0);
            for (std::size_t j=i+1;j<n;++j) a[row][j]=simplify(sub(a[row][j],mul(weight,a[i][j])));
            for (std::size_t j=0;j<columns;++j) rhs[row][j]=simplify(sub(rhs[row][j],mul(weight,rhs[i][j])));
        }
    }
    for(std::size_t ii=n;ii>0;--ii) {
        const auto i=ii-1;
        for(std::size_t k=0;k<columns;++k) {
            auto result=rhs[i][k];
            for (std::size_t j=i+1;j<n;++j) result=sub(result,mul(a[i][j],rhs[j][k]));
            rhs[i][k]=simplify(div(simplify(result),a[i][i]));
        }
    }
    return rhs;
}

Expr ScalarContext::determinant(Matrix matrix) {
    const auto n=matrix.size(); matrixSize(matrix,n,n);
    if(n>6) throw Error(7,"Symbolic determinant order exceeds 6.");
    std::function<Expr(std::size_t,unsigned)> laplace=[&](std::size_t row,unsigned columns) -> Expr {
        tick();
        if(row==n) return integer(1);
        auto result=integer(0);
        bool minus=false;
        for (std::size_t col=0;col<n;++col) {
            const unsigned bit=1u<<col;
            if ((columns&bit)==0u) continue;
            if (!isZero(matrix[row][col])) {
                const auto term=mul(matrix[row][col],laplace(row+1,columns^bit));
                result=minus?sub(result,term):add(result,term);
            }
            minus=!minus;
        }
        return result;
    };
    return simplify(laplace(0,(1u<<n)-1));
}

std::string ScalarContext::zero(const Expr& a) {
    if (!exact(a) || approximate()) return "unknown";
    const auto normal=simplify(a);
    if (isZero(normal)) return "proved";
    if (const auto finiteSign=sign(normal);finiteSign) return *finiteSign == 0 ? "proved" : "disproved";
    const auto allowed = state_->allowedSigns(normal);
    if (allowed && !(allowed & zeroSign)) return "disproved";
    return "unknown";
}

#include "symbolic_precision.inc"
#include "symbolic_mp_ode.inc"
#include "symbolic_mp_fractional_ode.inc"
#include "symbolic_mp_boundary.inc"
#include "symbolic_mp_complex_ode.inc"
#include "symbolic_mp_sparse_cg.inc"
#include "symbolic_mp_gmres.inc"
#include "symbolic_mp_linear.inc"
#include "symbolic_mp_lu.inc"
#include "symbolic_mp_complex_linear.inc"
#include "symbolic_gaussian_rational.inc"
#include "symbolic_precision_tensor_matmul.inc"
#include "symbolic_precision_tensor_variance.inc"
#include "symbolic_precision_tensor_order.inc"
#include "symbolic_precision_tensor_symmetry.inc"
#include "symbolic_precision_tensor_covariance.inc"
#include "symbolic_mp_eigen.inc"
#include "symbolic_mp_matrix_exp.inc"
#include "symbolic_mp_qr.inc"
#include "symbolic_mp_least_squares.inc"
#include "symbolic_mp_svd.inc"

std::complex<double> ScalarContext::numeric(const Expr& expression, const Bindings& bindings) {
    using Complex=std::complex<double>;
    std::unordered_map<const Node*,Complex> values;
    std::function<Complex(const Expr&)> evaluate=[&](const Expr& node) -> Complex {
        tick();
        if(const auto found=values.find(node.get());found!=values.end()) return found->second;
        Complex result;
        switch(node->kind) {
        case Kind::rational: result=node->value.convert_to<double>(); break;
        case Kind::approximate: result=node->approximation; break;
        case Kind::point: {
#ifdef PENTA_HAVE_MPFR
            const auto stored=readPoint(*node,node->bits);
            result=mpfr_get_d(stored.value,MPFR_RNDN);
            if(result.real()==0 && node->significand!="0")
                throw Error(2,"The stored MPFR coefficient underflows binary64.");
            break;
#else
            throw Error(4,"Multiple-precision evaluation requires the optional MPFR backend.");
#endif
        }
        case Kind::pi: result=std::numbers::pi; break;
        case Kind::imaginary: result={0,1}; break;
        case Kind::variable: {
            const auto found=bindings.find(node->name);
            if(found==bindings.end()) throw Error(1,"Missing numerical binding for symbolic identifier: "+node->name);
            result=found->second; break;
        }
        case Kind::sum: for(const auto& term:node->children) result+=evaluate(term); break;
        case Kind::product: result=1; for(const auto& term:node->children) result*=evaluate(term); break;
        case Kind::power: {
            const auto a=evaluate(node->children[0]);
            if(a==Complex{}&&node->exponent<0) throw Error(2,"Numerical symbolic denominator is zero.");
            result=complex()?std::pow(a,node->exponent):Complex(std::pow(a.real(),node->exponent)); break;
        }
        case Kind::function: {
            const auto a=evaluate(node->children[0]);
            const auto& name=node->name;
            try {
                if (name=="atan2") result=std::atan2(a.real(),evaluate(node->children[1]).real());
                else if (name=="hypot") result=std::hypot(a.real(),evaluate(node->children[1]).real());
                else if (name=="conj") result=std::conj(a);
                else if (name=="arg") result=std::arg(a);
                else if (name=="realpart") result=a.real();
                else if (name=="imagpart") result=a.imag();
                else if(symbolic::jacobiName(name)) {
                    const auto m=evaluate(node->children[1]).real();
                    if(m<0||m>1)throw std::domain_error("Jacobi parameter m must lie in [0,1].");
                    double cn=0,dn=0;
                    const auto sn=boost::math::jacobi_elliptic(std::sqrt(m),a.real(),&cn,&dn);
                    result=name=="jacobisn"?sn:name=="jacobicn"?cn:dn;
                }
                else if (complex()) result=algebra::scalar_math::evaluateComplex(name,a);
                else result=algebra::scalar_math::evaluateReal(name,a.real());
            } catch (const std::domain_error& error) {
                throw Error(2,error.what());
            } catch (const std::overflow_error& error) {
                throw Error(2,error.what());
            }
            break;
        }
        }
        if(!std::isfinite(result.real())||!std::isfinite(result.imag())||(!complex()&&result.imag()!=0))
            throw Error(2,"Symbolic value lies outside its declared finite numerical domain.");
        return values.emplace(node.get(),result).first->second;
    };
    return evaluate(require(expression));
}

void ScalarContext::checkConditions(const Bindings& bindings) {
    for(const auto& requirement:conditions()) {
        const auto v=numeric(requirement.expression,bindings);
        const auto& r=requirement.relation;
        const bool valid = r=="nonzero" ? v!=std::complex<double>{} : r=="positive" ? v.imag()==0 && v.real()>0 :
            r=="nonnegative" ? v.imag()==0 && v.real()>=0 : v.imag()!=0 || v.real()>0;
        if(!valid) throw Error(2,"Numerical binding violates symbolic condition: "+source(requirement.expression)+" is not "+r+'.');
    }
}

nlohmann::json expressionGraph(ScalarContext& context, const Expr& root) {
    using Json = nlohmann::json;
    std::function<Json(const Expr&, unsigned)> convert = [&](const Expr& input, unsigned depth) -> Json {
        context.tick();
        if (depth > 48) throw Error(7, "Structured symbolic expression exceeds its depth allowance.");
        const auto& node = *require(input);
        if (node.kind == Kind::rational)
            return {{"kind","rational"},{"numerator",numerator(node.value).str()},
                {"denominator",denominator(node.value).str()}};
        if (node.kind == Kind::variable) return {{"kind","symbol"},{"id",node.name}};
        if (node.kind == Kind::pi || node.kind == Kind::imaginary)
            return {{"kind","constant"},{"name",node.kind == Kind::pi ? "pi" : "I"}};
        if (node.kind == Kind::approximate)
            return {{"kind","approximate"},{"value",decimal64(node.approximation)},{"precision",17}};
        if (node.kind == Kind::point) {
            const auto [display,digits]=pointDisplay(node);
            return {{"kind","approximate"},{"value",display},{"precision",digits},
                {"significand",node.significand},{"exponent",node.exponent},{"precision_bits",node.bits}};
        }
        auto args = Json::array();
        for (const auto& child : node.children) args.push_back(convert(child, depth+1));
        if (node.kind == Kind::power)
            args.push_back({{"kind","rational"},{"numerator",std::to_string(node.exponent)},{"denominator","1"}});
        const auto name = node.kind == Kind::sum ? "add" : node.kind == Kind::product ? "mul" :
            node.kind == Kind::power ? "pow" : node.name;
        return {{"kind","call"},{"name",name},{"args",std::move(args)}};
    };
    return convert(root, 0);
}

Expr fromExpressionGraph(ScalarContext& context, const nlohmann::json& root) {
    using Json = nlohmann::json;
    std::function<Expr(const Json&, unsigned)> convert = [&](const Json& node, unsigned depth) -> Expr {
        context.tick();
        if (depth > 48) throw Error(7, "Structured symbolic expression exceeds its depth allowance.");
        const auto kind = node.at("kind").get<std::string>();
        if (kind == "rational") {
            const auto n = context.rational(node.at("numerator").get<std::string>());
            const auto d = context.rational(node.at("denominator").get<std::string>());
            return context.div(n, d);
        }
        if (kind == "symbol") return context.variable(node.at("id").get<std::string>());
        if (kind == "constant") {
            const auto name = node.at("name").get<std::string>();
            if (name == "pi") return context.pi();
            if (name == "E") return context.function("exp", {context.integer(1)});
            if (name == "I" && context.complex()) return context.parse("I");
            throw Error(1, "The provider constant cannot be materialized by the native scalar engine.");
        }
        if (kind == "approximate") {
            if (node.contains("precision_bits"))
                return context.point(node.at("significand").get<std::string>(), node.at("exponent").get<int>(),
                    node.at("precision_bits").get<unsigned>());
            const auto text = node.at("value").get<std::string>();
            if (node.value("precision",17)>17) return context.decimalPoint(text,node.at("precision").get<unsigned>());
            double number = 0;
            const auto read = std::from_chars(text.data(), text.data()+text.size(), number);
            if(read.ec != std::errc{} || read.ptr != text.data()+text.size())
                throw Error(1, "Unsupported approximate coefficient.");
            return context.approximate(number);
        }
        if (kind != "call") throw Error(1, "This provider expression is held as a structured result.");
        const auto name = node.at("name").get<std::string>();
        const auto& children = node.at("args");
        if (!children.is_array() || children.size() > 4096)
            throw Error(7, "Invalid structured symbolic operand list.");
        std::vector<Expr> args;
        args.reserve(children.size());
        for (const auto& child : children) args.push_back(convert(child, depth+1));
        if (name == "add" || name == "mul") {
            auto result = context.integer(name == "add" ? 0 : 1);
            for (const auto& child : args)
                result = name == "add" ? context.add(result, child) : context.mul(result, child);
            return result;
        }
        if (name == "pow" && args.size() == 2) {
            const auto& exponent = *args[1];
            if (exponent.kind == Kind::rational && exponent.value == Rational(1)/2)
                return context.function("sqrt", {args[0]});
            if (exponent.kind == Kind::rational && denominator(exponent.value) == 1 &&
                exponent.value >= -128 && exponent.value <= 128)
                return context.pow(args[0], exponent.value.convert_to<int>());
            throw Error(1, "Provider power exceeds the native exact power domain.");
        }
        return context.function(name, args);
    };
    return convert(root, 0);
}

std::string ScalarContext::source(const Expr& a) const { return require(a)->key; }

std::string ScalarContext::nativeSource(const Expr& value) const {
    const auto node=require(value);
    if(node->kind==Kind::point)
        throw Error(1,"Use an explicit evalf conversion before lowering an MPFR coefficient to binary64 code.");
    if(node->kind==Kind::power) {
        auto base="("+nativeSource(node->children.front())+")";
        auto power=std::abs(node->exponent);
        if(power!=1)base+="^"+std::to_string(power);
        return node->exponent<0?"(1/("+base+"))":std::move(base);
    }
    if(node->kind!=Kind::function&&node->kind!=Kind::sum&&node->kind!=Kind::product)
        return node->key;
    const bool function=node->kind==Kind::function;
    const char separator=function?',':node->kind==Kind::sum?'+':'*';
    auto result=function?node->name+"(":std::string("(");
    for(std::size_t i=0;i<node->children.size();++i) {
        if(i)result+=separator;
        result+=nativeSource(node->children[i]);
    }
    result+=')';
    if(result.size()>maxSource)throw Error(7,"Generated native scalar source exceeds 256 KiB.");
    return result;
}

namespace {
std::string texEscape(std::string_view name) {
    std::string out;
    for (const auto c:name) {
        switch(c) {
        case '_': out += "\\_"; break;
        case '{': case '}': case '$': case '#': case '&': case '%': out += '\\'; out += c; break;
        case '\\': out += "\\textbackslash{}"; break;
        case '^': out += "\\textasciicircum{}"; break;
        case '~': out += "\\textasciitilde{}"; break;
        default: out += c; break;
        }
    }
    return out;
}

std::string texIdentifier(std::string_view name) {
    // Keep the source and plain-text names intact. Conventional mathematical
    // display names such as theta1, phi2 and r1 receive typographic subscripts.
    static constexpr std::string_view greek[]{
        "alpha","beta","gamma","delta","epsilon","zeta","eta","theta","iota","kappa",
        "lambda","mu","nu","xi","omicron","pi","rho","sigma","tau","upsilon","phi","chi","psi","omega",
        "Gamma","Delta","Theta","Lambda","Xi","Pi","Sigma","Upsilon","Phi","Psi","Omega"};
    using GreekGlyph = std::pair<std::string_view,std::string_view>;
    static constexpr GreekGlyph unicodeGreek[]{
        {"α","alpha"},{"β","beta"},{"γ","gamma"},{"δ","delta"},{"ε","varepsilon"},
        {"ζ","zeta"},{"η","eta"},{"θ","theta"},{"ι","iota"},{"κ","kappa"},
        {"λ","lambda"},{"μ","mu"},{"ν","nu"},{"ξ","xi"},{"ο","omicron"},
        {"π","pi"},{"ρ","rho"},{"σ","sigma"},{"τ","tau"},{"υ","upsilon"},
        {"φ","varphi"},{"χ","chi"},{"ψ","psi"},{"ω","omega"},
        {"ϵ","epsilon"},{"ϑ","vartheta"},{"ϕ","phi"},{"ϖ","varpi"},{"ϱ","varrho"},{"ς","varsigma"},
        {"Γ","Gamma"},{"Δ","Delta"},{"Θ","Theta"},{"Λ","Lambda"},{"Ξ","Xi"},{"Π","Pi"},
        {"Σ","Sigma"},{"Υ","Upsilon"},{"Φ","Phi"},{"Ψ","Psi"},{"Ω","Omega"}};
    const auto greekName=[&](std::string_view word)->std::string_view {
        if(std::find(std::begin(greek),std::end(greek),word)!=std::end(greek))return word;
        const auto it=std::ranges::find(unicodeGreek,word,&GreekGlyph::first);
        return it==std::end(unicodeGreek)?std::string_view{}:it->second;
    };
    const auto piece=[&](std::string_view word) {
        if (word == "ell" || word == "ℓ") return std::string("\\ell");
        const auto command=greekName(word);
        if (command == "omicron") return std::string("o");
        if (!command.empty()) return std::string("\\")+std::string(command);
        if(word.size()==1&&identifierStart(word.front())&&word.front()!='_') return texEscape(word);
        return "\\mathrm{"+texEscape(word)+'}';
    };
    const auto underscore=name.find('_');
    if(underscore>0&&underscore!=std::string_view::npos&&name.find('_',underscore+1)==std::string_view::npos)
        return piece(name.substr(0,underscore))+"_{"+texEscape(name.substr(underscore+1))+'}';
    const auto firstDigit=name.find_last_not_of("0123456789");
    if(firstDigit!=std::string_view::npos&&firstDigit+1<name.size()) {
        const auto base=name.substr(0,firstDigit+1);
        if(!greekName(base).empty()||(base.size()==1&&identifierStart(base.front())&&base.front()!='_'))
            return piece(base)+"_{"+texEscape(name.substr(firstDigit+1))+'}';
    }
    return piece(name);
}

enum class Binding { sum, product, power, atom };

struct Formula {
    std::string body;
    Binding binding = Binding::atom;
    bool negative = false;
    bool number = false;
};

class Presentation {
public:
    Presentation(const Names& names, bool tex) : names_(names), tex_(tex) {}

    std::string print(const Expr& a) const { return write(format(a)); }

private:
    std::string parentheses(std::string value) const {
        return tex_ ? "\\left("+value+"\\right)" : '('+value+')';
    }

    std::string write(Formula formula, Binding surrounding = Binding::sum) const {
        if (formula.negative) {
            if (formula.binding == Binding::sum) formula.body = parentheses(std::move(formula.body));
            formula.body.insert(0, tex_ ? "-" : "\u2212");
            if (surrounding >= Binding::power) return parentheses(std::move(formula.body));
        } else if (formula.binding < surrounding) {
            return parentheses(std::move(formula.body));
        }
        return std::move(formula.body);
    }

    Formula integer(const Integer& value) const {
        return {value.str(), Binding::atom, false, true};
    }

    Formula fraction(Formula top, Formula bottom) const {
        const bool negative = top.negative != bottom.negative;
        top.negative = bottom.negative = false;
        if (tex_) return {"\\frac{"+write(std::move(top))+"}{"+write(std::move(bottom))+'}', Binding::atom, negative};
        return {write(std::move(top),Binding::product)+" / "+write(std::move(bottom),Binding::power),
                Binding::product, negative};
    }

    std::string exponent(unsigned value) const {
        auto digits = std::to_string(value);
        if (tex_) return "^{"+digits+'}';
        static constexpr std::string_view superscripts[]{
            "\u2070","\u00B9","\u00B2","\u00B3","\u2074","\u2075","\u2076","\u2077","\u2078","\u2079"};
        std::string raised;
        for (const auto digit : digits) raised += superscripts[digit-'0'];
        return raised;
    }

    Formula power(const Expr& base, unsigned n) const {
        auto body = format(base);
        if (n == 1) return body;
        return {write(std::move(body),Binding::atom)+exponent(n), Binding::power};
    }

    Formula product(std::vector<Formula> factors) const {
        if (factors.empty()) return {"1",Binding::atom,false,true};
        if (factors.size()==1) return std::move(factors.front());
        std::string body;
        bool negative = false, previousNumber = false;
        for (auto& factor : factors) {
            negative = negative != factor.negative;
            factor.negative = false;
            if (!body.empty()) {
                if (previousNumber && factor.number) body += tex_ ? "\\cdot " : " \u00B7 ";
                else body += tex_ ? "\\," : "\u2009";
            }
            previousNumber = factor.number;
            body += write(std::move(factor),Binding::product);
        }
        return {std::move(body),Binding::product,negative};
    }

    static const Expr* imaginaryPoint(const Expr& a) {
        if(a->kind!=Kind::product||a->children.size()!=2)return nullptr;
        const auto& first=a->children[0];
        const auto& second=a->children[1];
        if(first->kind==Kind::point&&second->kind==Kind::imaginary)return &first;
        if(second->kind==Kind::point&&first->kind==Kind::imaginary)return &second;
        return nullptr;
    }

    Formula product(const Expr& a) const {
        if(const auto* coefficient=imaginaryPoint(a)) {
            Formula unit{tex_?"\\mathrm{i}":"i"};
            if((*coefficient)->exponent==0&&
                ((*coefficient)->significand=="1"||(*coefficient)->significand=="-1")) {
                unit.negative=(*coefficient)->significand=="-1";
                return unit;
            }
            return product({format(*coefficient),std::move(unit)});
        }
        std::vector<Formula> top, bottom, other;
        bool negative = false;
        for (const auto& child : a->children) {
            if (child->kind == Kind::rational) {
                Integer n = numerator(child->value);
                const auto d = denominator(child->value);
                negative = n < 0;
                if (negative) n = -n;
                if (n != 1) top.push_back(integer(n));
                if (d != 1) bottom.push_back(integer(d));
            } else if (child->kind == Kind::power && child->exponent < 0) {
                bottom.push_back(power(child->children[0],static_cast<unsigned>(-child->exponent)));
            } else if (child->kind == Kind::approximate || child->kind == Kind::point || child->kind == Kind::pi || child->kind == Kind::imaginary ||
                       (child->kind == Kind::function && child->name == "sqrt" && child->children[0]->kind == Kind::rational)) {
                top.push_back(format(child));
            } else {
                other.push_back(format(child));
            }
        }
        for (auto& factor:other) top.push_back(std::move(factor));
        auto result = bottom.empty() ? product(std::move(top)) : fraction(product(std::move(top)),product(std::move(bottom)));
        result.negative = result.negative != negative;
        return result;
    }

    Formula approximate(double value) const {
        std::array<char,48> buffer{};
        const auto printed = std::to_chars(buffer.data(),buffer.data()+buffer.size(),std::abs(value),
                                           std::chars_format::general);
        if (printed.ec != std::errc{}) throw Error(4,"Cannot display an approximate symbolic coefficient.");
        std::string body(buffer.data(),printed.ptr);
        if (const auto at=body.find('e'); at!=std::string::npos) {
            const auto scale=std::stoi(body.substr(at+1));
            body.resize(at);
            if (tex_) body += "\\times 10^{"+std::to_string(scale)+'}';
            else body += "\u00D710"+std::string(scale<0 ? "\u207B" : "")+exponent(static_cast<unsigned>(std::abs(scale)));
        }
        if (tex_) body = "\\widetilde{"+body+'}';
        else body = "[\u2248 "+body+']';
        return {std::move(body), Binding::atom, value < 0, true};
    }

    Formula function(const Expr& a) const {
        auto arg = format(a->children[0]);
        const auto& name = a->name;
        if (name == "caputo") {
            const auto time=write(format(a->children[1]));
            const auto alpha=write(format(a->children[2]));
            const auto lower=write(format(a->children[3]));
            const auto value=write(std::move(arg));
            return {tex_ ? "{}^{\\mathrm{C}}D_{"+lower+"}^{"+alpha+"}"+parentheses(value) :
                "CaputoD("+value+", "+time+", "+alpha+", "+lower+")"};
        }
        if (name == "sqrt")
            return {tex_ ? "\\sqrt{"+write(std::move(arg))+'}' : "\u221A"+write(std::move(arg),Binding::atom)};
        if (name == "cbrt")
            return {tex_ ? "\\sqrt[3]{"+write(std::move(arg))+'}' : "\u221B"+write(std::move(arg),Binding::atom)};
        if (name == "abs")
            return {tex_ ? "\\left|"+write(std::move(arg))+"\\right|" : '|'+write(std::move(arg))+'|'};
        if (name == "exp") {
            auto text = write(std::move(arg),tex_ ? Binding::sum : Binding::power);
            return {tex_ ? "\\mathrm{e}^{"+text+'}' : "e^"+text,Binding::power};
        }
        auto argument = write(std::move(arg));
        if (a->children.size()>1)
            argument += (tex_ ? ",\\," : ", ")+write(format(a->children[1]));
        const auto label = name == "log10" ? "log\u2081\u2080" : name == "log2" ? "log\u2082" :
            name == "realpart" ? "Re" : name == "imagpart" ? "Im" :
            (name == "asin" || name == "acos" || name == "atan" || name == "asec" || name == "acsc" ||
             name == "acot") ? "arc"+name.substr(1) : name;
        if (!tex_) return {label+parentheses(std::move(argument))};
        static constexpr std::string_view commands[]{"sin","cos","tan","cot","sec","csc","sinh","cosh","tanh","log"};
        const auto operation = name=="log10" ? "\\log_{10}" : name=="log2" ? "\\log_{2}" :
            std::find(std::begin(commands),std::end(commands),label) != std::end(commands)
            ? '\\'+label : "\\operatorname{"+label+'}';
        return {operation+parentheses(std::move(argument))};
    }

    Formula format(const Expr& a) const {
        switch (a->kind) {
        case Kind::rational: {
            Integer n=numerator(a->value);
            const auto d=denominator(a->value);
            const bool negative=n<0;
            if (negative) n=-n;
            auto value=d==1 ? integer(n) : fraction(integer(n),integer(d));
            value.negative=negative;
            return value;
        }
        case Kind::approximate: return approximate(a->approximation);
        case Kind::point: {
            auto digits=pointDisplay(*a).first;
            const bool negative=digits.front()=='-';
            if(negative)digits.erase(0,1);
            if(const auto exp=digits.find('e');tex_ && exp!=std::string::npos)
                digits=digits.substr(0,exp)+"\\times 10^{"+digits.substr(exp+1)+'}';
            return {std::move(digits),Binding::atom,negative,true};
        }
        case Kind::pi: return {tex_ ? "\\pi" : "\u03C0"};
        case Kind::imaginary: return {tex_ ? "\\mathrm{i}" : "i"};
        case Kind::variable: {
            const auto found=names_.find(a->name);
            const auto& name=found==names_.end() ? a->name : found->second;
            return {tex_ ? texIdentifier(name) : name};
        }
        case Kind::sum: {
            if(a->children.size()==2&&imaginaryPoint(a->children[0])&&a->children[1]->kind==Kind::point) {
                auto body=write(format(a->children[1]));
                auto imaginary=format(a->children[0]);
                body+=imaginary.negative?(tex_?" - ":" \u2212 "):" + ";
                imaginary.negative=false;
                body+=write(std::move(imaginary),Binding::product);
                return {std::move(body),Binding::sum};
            }
            std::string body;
            for (const auto& child : a->children) {
                auto term = format(child);
                if (body.empty()) {
                    body = write(std::move(term));
                } else {
                    body += term.negative ? (tex_ ? " - " : " \u2212 ") : " + ";
                    term.negative=false;
                    body += write(std::move(term),Binding::product);
                }
            }
            return {std::move(body),Binding::sum};
        }
        case Kind::product: return product(a);
        case Kind::power: {
            auto value=power(a->children[0],static_cast<unsigned>(std::abs(a->exponent)));
            return a->exponent<0 ? fraction({"1"},std::move(value)) : std::move(value);
        }
        case Kind::function: return function(a);
        }
        throw Error(4,"Unknown symbolic expression kind.");
    }

    const Names& names_;
    bool tex_;
};
}

std::string ScalarContext::plain(const Expr& a, const Names& names) const { return Presentation(names,false).print(require(a)); }
std::string ScalarContext::latex(const Expr& a, const Names& names) const { return Presentation(names,true).print(require(a)); }
}
