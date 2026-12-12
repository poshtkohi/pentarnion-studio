// Shared Buchberger construction with checked generator certificates.
template<class PolynomialRing, class Poly>
void verifyCombination(PolynomialRing& ring, const Poly& expected, const Poly& remainder,
                       const std::vector<Poly>& generators, const std::vector<Poly>& quotients) {
    if (generators.size() != quotients.size()) throw Error(4, "Invalid certificate width.");
    auto recovered = remainder;
    for (std::size_t i = 0; i < generators.size(); ++i)
        ring.addScaled(recovered, ring.multiply(generators[i], quotients[i]), {}, 1);
    if (recovered != expected) throw Error(4, "Exact polynomial certificate verification failed.");
}

template<class Poly>
struct GroebnerResult {
    std::vector<Poly> generators;
    std::vector<std::vector<Poly>> certificates;
};
template<class PolynomialRing, class Poly>
GroebnerResult<Poly> groebner(PolynomialRing& ring, const std::vector<Poly>& input) {
    GroebnerResult<Poly> basis;
    std::vector<std::pair<std::size_t, std::size_t>> pairs;
    const auto append = [&](Poly poly, std::vector<Poly> certificate) {
        if (basis.generators.size() == maxBasis) throw Error(7, "Groebner basis exceeded 48 generators.");
        const auto at = basis.generators.size();
        for (std::size_t i = 0; i < at; ++i) pairs.emplace_back(i, at);
        verifyCombination(ring, poly, ring.zero(), input, certificate);
        basis.generators.push_back(std::move(poly));
        basis.certificates.push_back(std::move(certificate));
    };
    for (std::size_t i = 0; i < input.size(); ++i) {
        if (input[i].empty()) continue;
        auto certificate = std::vector<Poly>(input.size(), ring.zero());
        certificate[i] = ring.constant(ring.reciprocal(input[i].rbegin()->second));
        append(ring.monic(input[i]), std::move(certificate));
    }
    for (std::size_t pair = 0; pair < pairs.size(); ++pair) {
        ring.context.tick();
        const auto [i, j] = pairs[pair];
        const auto& x = basis.generators[i].rbegin()->first;
        const auto& y = basis.generators[j].rbegin()->first;
        const auto lcm = lcmMonomial(x, y);
        // Buchberger's product criterion applies to relatively prime leading monomials.
        if (degree(lcm) == degree(x) + degree(y)) continue;
        const auto left = quotientMonomial(lcm, x), right = quotientMonomial(lcm, y);
        auto s = ring.zero();
        ring.addScaled(s, basis.generators[i], left, 1);
        ring.addScaled(s, basis.generators[j], right, -1);
        auto division = ring.divide(std::move(s), basis.generators);
        if (division.remainder.empty()) continue;

        std::vector<Poly> certificate(input.size(), ring.zero());
        for (std::size_t index = 0; index < input.size(); ++index) {
            ring.addScaled(certificate[index], basis.certificates[i][index], left, 1);
            ring.addScaled(certificate[index], basis.certificates[j][index], right, -1);
            for (std::size_t k = 0; k < basis.generators.size(); ++k) {
                const auto term = ring.multiply(division.quotients[k], basis.certificates[k][index]);
                ring.addScaled(certificate[index], term, {}, -1);
            }
            auto normalized = ring.zero();
            ring.addScaled(normalized, certificate[index], {}, ring.reciprocal(division.remainder.rbegin()->second));
            certificate[index] = std::move(normalized);
        }
        append(ring.monic(division.remainder), std::move(certificate));
    }
    return basis;
}

