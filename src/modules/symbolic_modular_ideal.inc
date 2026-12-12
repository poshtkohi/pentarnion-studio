// Included by symbolic_polynomials.cpp after the exact polynomial helpers.
namespace modular_ideal {
using modular_matrix::PrimeField;
using modular_matrix::Residue;
using ModularPolynomial = std::map<Monomial, Residue, MonomialOrder>;

struct Division {
    std::vector<ModularPolynomial> quotients;
    ModularPolynomial remainder;
};

class ModularRing {
public:
    ModularRing(Ring& input, Residue prime)
        : context(input.context), sourceRing(input), modulus(prime), field(context, prime) {}

    ModularPolynomial zero() const { return ModularPolynomial(MonomialOrder{sourceRing.order}); }

    ModularPolynomial constant(Residue value) {
        auto out = zero();
        addTerm(out, {}, value);
        return out;
    }

    Residue reciprocal(Residue value) const { return field.reciprocal(value); }

    ModularPolynomial monic(const ModularPolynomial& value) {
        auto normalized = zero();
        if (!value.empty()) addScaled(normalized, value, {}, reciprocal(value.rbegin()->second));
        return normalized;
    }

    void addScaled(ModularPolynomial& output, const ModularPolynomial& value, const Monomial& monomial,
                   Residue scale) {
        scale = normalize(scale);
        if (scale == 0) return;
        for (const auto& [exponents, coefficient] : value)
            addTerm(output, productMonomial(exponents, monomial), field.multiply(coefficient, scale));
    }

    ModularPolynomial multiply(const ModularPolynomial& a, const ModularPolynomial& b) {
        auto product = zero();
        for (const auto& [monomial, coefficient] : a)
            addScaled(product, b, monomial, coefficient);
        return product;
    }

    Division divide(ModularPolynomial dividend, const std::vector<ModularPolynomial>& divisors) {
        Division answer{std::vector<ModularPolynomial>(divisors.size(), zero()), zero()};
        for (const auto& divisor : divisors)
            if (divisor.empty() || divisor.rbegin()->second != 1)
                throw Error(4, "An internal prime-field division requires monic nonzero divisors.");
        while (!dividend.empty()) {
            context.tick(divisors.size() + 1);
            const auto [monomial, coefficient] = *dividend.rbegin();
            auto selected = divisors.size();
            for (std::size_t i = 0; i < divisors.size(); ++i) {
                if (divides(divisors[i].rbegin()->first, monomial)) {
                    selected = i;
                    break;
                }
            }
            if (selected == divisors.size()) {
                dividend.erase(monomial);
                addTerm(answer.remainder, monomial, coefficient);
                continue;
            }
            const auto quotient = quotientMonomial(monomial, divisors[selected].rbegin()->first);
            addTerm(answer.quotients[selected], quotient, coefficient);
            addScaled(dividend, divisors[selected], quotient, -coefficient);
        }
        return answer;
    }

    ModularPolynomial read(const Json& source) {
        const auto exact = sourceRing.polynomial(source);
        if (context.approximate() || !context.conditions().empty())
            throw Error(1, "Prime-field ideals require exact polynomial source without domain conditions.");
        if (exact.size() > 256)
            throw Error(7, "A prime-field input polynomial exceeds 256 terms.");
        auto output = zero();
        for (const auto& [monomial, coefficient] : exact) {
            if (degree(monomial) > 24)
                throw Error(7, "A prime-field input polynomial exceeds degree 24.");
            const auto denominatorResidue = reduceInteger(denominator(coefficient));
            if (denominatorResidue == 0)
                throw Error(1, "A rational coefficient denominator vanishes modulo the selected prime.");
            const auto residue = field.multiply(reduceInteger(numerator(coefficient)),
                                                reciprocal(denominatorResidue));
            addTerm(output, monomial, residue);
        }
        return output;
    }

    Json sources(const std::vector<ModularPolynomial>& values) {
        auto entries = Json::array();
        for (const auto& input : values) {
            auto canonical = sourceRing.zero();
            for (const auto& [monomial, coefficient] : input)
                sourceRing.addTerm(canonical, monomial, Rational(coefficient));
            entries.push_back(sourceRing.source(canonical));
        }
        return entries;
    }

    ScalarContext& context;

private:
    Ring& sourceRing;
    Residue modulus;
    PrimeField field;

    Residue normalize(Residue value) const {
        value %= modulus;
        return value >= 0 ? value : value + modulus;
    }

    Residue reduceInteger(const Integer& exact) const {
        const Integer residue = exact % modulus;
        return normalize(residue.convert_to<Residue>());
    }

    void addTerm(ModularPolynomial& output, const Monomial& monomial, Residue value) {
        context.tick();
        if (value == 0) return;
        auto [position, inserted] = output.try_emplace(monomial, value);
        if (!inserted) {
            position->second = field.add(position->second, value);
            if (position->second == 0) output.erase(position);
        }
        if (output.size() > maxTerms) throw Error(7, "A sparse polynomial exceeds 4096 terms.");
    }
};

using Basis = GroebnerResult<ModularPolynomial>;

void changeCertificate(ModularRing& ring, std::vector<ModularPolynomial>& certificate,
                       const std::vector<ModularPolynomial>& source, const ModularPolynomial& multiplier,
                       Residue sign) {
    if (multiplier.empty()) return;
    for (std::size_t column = 0; column < certificate.size(); ++column)
        ring.addScaled(certificate[column], ring.multiply(source[column], multiplier), {}, sign);
}

Basis reducedBasis(ModularRing& ring, const std::vector<ModularPolynomial>& original) {
    const auto initial = groebner(ring, original);
    std::vector<std::size_t> minimal;
    for (std::size_t i = 0; i < initial.generators.size(); ++i) {
        const auto& leading = initial.generators[i].rbegin()->first;
        bool redundant = false;
        for (std::size_t j = 0; j < initial.generators.size(); ++j) {
            const auto& candidate = initial.generators[j].rbegin()->first;
            if (divides(candidate, leading) && (candidate != leading || j < i)) {
                redundant = true;
                break;
            }
        }
        if (!redundant) minimal.push_back(i);
    }
    std::sort(minimal.begin(), minimal.end(), [&](std::size_t i, std::size_t j) {
        return initial.generators[i].key_comp()(initial.generators[j].rbegin()->first,
                                                initial.generators[i].rbegin()->first);
    });

    Basis reduced;
    for (const auto index : minimal) {
        std::vector<std::size_t> others;
        std::vector<ModularPolynomial> divisors;
        for (const auto other : minimal) {
            if (other == index) continue;
            others.push_back(other);
            divisors.push_back(initial.generators[other]);
        }
        auto division = ring.divide(initial.generators[index], divisors);
        if (division.remainder.empty() || division.remainder.rbegin()->first !=
            initial.generators[index].rbegin()->first || division.remainder.rbegin()->second != 1)
            throw Error(4, "Prime-field basis reduction changed a minimal leading term.");
        auto certificate = initial.certificates[index];
        for (std::size_t k = 0; k < others.size(); ++k)
            changeCertificate(ring, certificate, initial.certificates[others[k]], division.quotients[k], -1);
        verifyCombination(ring, division.remainder, ring.zero(), original, certificate);
        reduced.generators.push_back(std::move(division.remainder));
        reduced.certificates.push_back(std::move(certificate));
    }

    for (const auto& polynomial : original)
        if (!ring.divide(polynomial, reduced.generators).remainder.empty())
            throw Error(4, "A source generator failed the prime-field ideal equality check.");
    for (std::size_t i = 0; i < reduced.generators.size(); ++i) {
        const auto& polynomial = reduced.generators[i];
        for (const auto& [monomial, coefficient] : polynomial) {
            (void)coefficient;
            ring.context.tick(reduced.generators.size()+1);
            for (std::size_t j = 0; j < reduced.generators.size(); ++j) {
                const auto& leading = reduced.generators[j].rbegin()->first;
                if (divides(leading, monomial) && (i != j || monomial != leading))
                    throw Error(4, "A returned prime-field basis term is reducible.");
            }
        }
        for (std::size_t j = 0; j < i; ++j) {
            const auto& left = polynomial.rbegin()->first;
            const auto& right = reduced.generators[j].rbegin()->first;
            const auto common = lcmMonomial(left, right);
            auto s = ring.zero();
            ring.addScaled(s, polynomial, quotientMonomial(common, left), 1);
            ring.addScaled(s, reduced.generators[j], quotientMonomial(common, right), -1);
            if (!ring.divide(std::move(s), reduced.generators).remainder.empty())
                throw Error(4, "A prime-field S-pair did not reduce to zero.");
        }
    }
    return reduced;
}

#include "symbolic_modular_elimination.inc"
#include "symbolic_modular_primary.inc"

Json execute(Ring& source,const Json& request,std::string_view operation) {
    const bool normalForm=operation=="modular_normal_form";
    const bool elimination=operation=="modular_eliminate";
    const bool saturation=operation=="modular_saturate";
    if((elimination||saturation)&&source.order!=Order::lex)
        throw Error(1,"Prime-field elimination and saturation require lexicographic order.");
    const auto& modulus = request.at("prime");
    if (!modulus.is_number_integer() || modulus < 2 || modulus > modular_matrix::maximumPrime)
        throw Error(1, "Use a prime integer from 2 to 2147483647.");
    if (source.ids.size() > 4 || source.context.complex() || source.context.approximate() ||
        !source.context.conditions().empty())
        throw Error(1, "Prime-field ideals require up to four variables and exact polynomial source.");
    const auto prime = modulus.get<Residue>();
    const bool primary=operation=="modular_primary_decompose";
    ModularRing ring(source, prime);
    const auto& inputs = request.at(normalForm ? "rhs" : "entries");
    if (!inputs.is_array() || inputs.size() > 8)
        throw Error(1, "A prime-field ideal accepts up to eight polynomial generators.");
    std::vector<ModularPolynomial> original;
    for (const auto& generator : inputs)
        original.push_back(ring.read(generator));

    auto answer = status("algebraic_certificate_verified", "complete_within_stated_domain_or_search_class");
    answer["provider"] = {{"name","studio_native_prime_field_ideals"},{"version","1"}};
    answer["coefficient_domain"] = "prime_field";
    answer["prime"] = prime;
    answer["order"] = request.value("order",std::string("lex"));
    answer["variables"] = source.ids;
    answer["columns"] = 1;
    if(saturation)return saturate(source,ring,prime,original,request,std::move(answer));
    auto basis=reducedBasis(ring,original);
    if(primary) {
        if(prime>maxPrimaryPrime) {
            std::string obstruction;
            (void)finitePrimaryMonomials(ring,basis,source.ids.size(),obstruction);
            if(obstruction!="positive_dimensional_quotient")
                throw Error(1,"Finite primary decomposition supports prime moduli up to 257.");
            if(auto product=finiteMonomialProduct(source,ring,prime,basis,answer))return std::move(*product);
            if(auto coupled=coupledPrimary(source,ring,prime,basis,answer))return std::move(*coupled);
            answer.update(Json{{"representation","prime_field_primary_decomposition"},{"complete",0},
                {"component_count",0},{"execution","partial"},{"coverage","unresolved"},
                {"evidence","exact_quotient_scope_checked"},{"verification","unresolved_primary_decomposition"},
                {"outcome","positive_dimensional_quotient"},{"diagnostic",
                 "No direct positive-dimensional certificate was found. Finite Frobenius leaves require a prime at most 257."}});
            return answer;
        }
        auto result=finitePrimary(source,ring,prime,basis,answer);
        if(result.at("outcome")=="positive_dimensional_quotient") {
            if(auto product=finiteMonomialProduct(source,ring,prime,basis,answer))return std::move(*product);
            if(auto coupled=coupledPrimary(source,ring,prime,basis,std::move(answer)))return std::move(*coupled);
        }
        return result;
    }
    if(elimination)return eliminate(source,ring,original,basis,request,std::move(answer));
    if(!normalForm) {
        storeProjection(answer,ring,basis);
        return answer;
    }
    const auto& supplied = request.at("entries");
    if (!supplied.is_array() || supplied.size() != 1)
        throw Error(1, "A prime-field normal form requires one polynomial.");
    const auto input = ring.read(supplied.front());
    auto division = ring.divide(input, basis.generators);
    std::vector<ModularPolynomial> certificate(original.size(), ring.zero());
    for (std::size_t i = 0; i < basis.generators.size(); ++i)
        changeCertificate(ring, certificate, basis.certificates[i], division.quotients[i], 1);
    verifyCombination(ring, input, division.remainder, original, certificate);
    answer["entries"] = ring.sources({division.remainder});
    answer["rows"] = 1;
    answer["member"] = division.remainder.empty();
    answer["quotients"] = ring.sources(certificate);
    return answer;
}
} // namespace modular_ideal
