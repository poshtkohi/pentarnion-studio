// Common monomial arithmetic for the exact polynomial coefficient domains.
constexpr unsigned maxVariables = 8;
constexpr unsigned maxDegree = 128;
constexpr unsigned maxTerms = 4096;
constexpr unsigned maxBasis = 48;
constexpr unsigned maxGenerators = 16;
using Monomial = std::array<std::uint8_t, maxVariables>;

unsigned degree(const Monomial& monomial) {
    return std::accumulate(monomial.begin(), monomial.end(), 0u);
}

enum class Order { lex, grlex, grevlex };
Order parseOrder(const Json& request) {
    const auto text = request.value("order", std::string("lex"));
    if (text == "lex") return Order::lex;
    if (text == "grlex") return Order::grlex;
    if (text == "grevlex") return Order::grevlex;
    throw Error(1, "Polynomial order must be lex, grlex or grevlex.");
}

struct MonomialOrder {
    Order order;
    bool operator()(const Monomial& a, const Monomial& b) const {
        if (order != Order::lex) {
            const auto da = degree(a), db = degree(b);
            if (da != db) return da < db;
        }
        if (order == Order::grevlex)
            return std::lexicographical_compare(a.rbegin(), a.rend(), b.rbegin(), b.rend(), std::greater<>{});
        return a < b;
    }
};

Monomial productMonomial(const Monomial& a, const Monomial& b) {
    Monomial out{};
    if (degree(a) + degree(b) > maxDegree)
        throw Error(7, "Polynomial intermediate degree exceeds 128.");
    std::transform(a.begin(), a.end(), b.begin(), out.begin(), std::plus<>{});
    return out;
}

bool divides(const Monomial& divisor, const Monomial& dividend) {
    for (std::size_t i = 0; i < maxVariables; ++i)
        if (divisor[i] > dividend[i]) return false;
    return true;
}

Monomial quotientMonomial(const Monomial& dividend, const Monomial& divisor) {
    Monomial out{};
    std::transform(dividend.begin(), dividend.end(), divisor.begin(), out.begin(), std::minus<>{});
    return out;
}

Monomial lcmMonomial(const Monomial& a, const Monomial& b) {
    Monomial out{};
    std::transform(a.begin(), a.end(), b.begin(), out.begin(),
                   [](auto x, auto y) { return std::max(x, y); });
    if (degree(out) > maxDegree) throw Error(7, "A polynomial LCM exceeds degree 128.");
    return out;
}

