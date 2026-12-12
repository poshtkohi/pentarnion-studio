#include "ordered_identity.hpp"
#include "algebra/universal.hpp"
#include "ode/native_internal.hpp"
#include "symbolic/ordered_rewrite.hpp"
#include "symbolic/pent_symbolic.hpp"

#include <boost/multiprecision/cpp_int.hpp>
#include <algorithm>
#include <array>
#include <cctype>
#include <limits>
#include <numeric>
#include <optional>
#include <sstream>
#include <stdexcept>

namespace penta::ordered {
namespace {
using Rational = boost::multiprecision::cpp_rational;
using BigInt = boost::multiprecision::cpp_int;
using Exact = std::array<Rational, 2>;
constexpr std::array variableNames{"x", "y", "z", "w", "v"};
constexpr std::array basisNames{"1", "i", "j", "k", "ell"};
constexpr std::size_t nodeLimit = 384, termLimit = 48, expressionLimit = 15000;

std::string algebraName(std::string_view algebra) {
    if (algebra == "quaternion") return "quaternion";
    if (algebra == "A_gamma_v1") return "A_gamma_v1";
    throw std::invalid_argument("Ordered evidence supports Hamilton quaternions and Pentarnions at gamma=1.");
}

BigInt integer(std::string_view text) {
    if (text.empty()) throw std::invalid_argument("Missing rational integer.");
    const bool negative = text.front() == '-';
    if (negative) text.remove_prefix(1);
    if (text.empty() || text.size() > 60 || !std::all_of(text.begin(), text.end(), [](unsigned char c) {
            return std::isdigit(c) != 0;
        })) throw std::invalid_argument("Use bounded decimal integers in exact rational coefficients.");
    BigInt result = 0;
    for (const char c : text) { result *= 10; result += c - '0'; }
    return negative ? -result : result;
}

Rational rational(std::string_view text) {
    const auto slash = text.find('/');
    Rational result(integer(text.substr(0, slash)));
    if (slash != text.npos) {
        const auto denominator = integer(text.substr(slash + 1));
        if (denominator <= 0) throw std::invalid_argument("Exact rational denominators must be positive.");
        result /= denominator;
    }
    return result;
}

std::string text(const Rational& value) {
    std::ostringstream out;
    out << value;
    return out.str();
}

unsigned index(const Json& value, unsigned limit, const char* context) {
    if (!value.is_number_unsigned() && !value.is_number_integer()) throw std::invalid_argument(context);
    const auto n = value.get<std::uint64_t>();
    if (!n || n > limit) throw std::invalid_argument(context);
    return static_cast<unsigned>(n);
}

std::vector<std::array<unsigned, 5>> occurrences(const Claim& claim) {
    std::vector<std::array<unsigned, 5>> count(claim.nodes.size());
    for (std::size_t i = 0; i < count.size(); ++i) {
        const auto& node = claim.nodes[i];
        if (node.variable) count[i][node.variable - 1] = 1;
        else for (std::size_t j = 0; j < count[i].size(); ++j)
            count[i][j] = std::min(6u, count[node.left - 1][j] + count[node.right - 1][j]);
    }
    return count;
}

void checkStructure(Claim& claim) {
    if (claim.nodes.empty() || claim.nodes.size() > nodeLimit || claim.terms.empty() ||
        claim.terms.size() > termLimit || claim.variables.empty() || claim.variables.size() > variableNames.size())
        throw std::invalid_argument("The ordered claim exceeds the supported node, term or variable count.");
    for (std::size_t i = 0; i != claim.nodes.size(); ++i) {
        const auto& node = claim.nodes[i];
        if (node.variable ? (node.variable > claim.variables.size() || node.left || node.right) :
            (!node.left || !node.right || node.left > i || node.right > i))
            throw std::invalid_argument("Ordered child references must precede their parent and variable nodes have no children.");
    }
    const auto count = occurrences(claim);
    unsigned degree = 0;
    std::vector<bool> used(claim.nodes.size(), false);
    for (auto& item : claim.terms) {
        if (!item.root || item.root > claim.nodes.size()) throw std::invalid_argument("Ordered root is outside the claim.");
        const auto c = rational(item.coefficient);
        constexpr int coefficientBound = 1000000;
        if (!c || boost::multiprecision::abs(boost::multiprecision::numerator(c)) > coefficientBound ||
            boost::multiprecision::denominator(c) > coefficientBound)
            throw std::invalid_argument("Term coefficients must be nonzero bounded rationals.");
        item.coefficient = text(c);
        const auto& r = count[item.root - 1];
        const auto d = std::accumulate(r.begin(), r.end(), 0u);
        if (!d || d > 5 || (degree && degree != d))
            throw std::invalid_argument("Use a homogeneous ordered polynomial of degree one through five.");
        degree = d;
        used[item.root - 1] = true;
    }
    for (std::size_t i = used.size(); i-- > 0;) {
        if (!used[i]) throw std::invalid_argument("An ordered claim contains unreachable nodes.");
        const auto& node = claim.nodes[i];
        if (!node.variable) { used[node.left - 1] = true; used[node.right - 1] = true; }
    }
    if (claim.degree && claim.degree != degree) throw std::invalid_argument("Declared polynomial degree differs from the trees.");
    claim.degree = degree;
}

unsigned appendWord(Claim& claim, const Json& node) {
    if (node.value("kind", "") == std::string_view("label")) {
        const auto name = node.at("label").get<std::string>();
        const auto at = std::find(claim.variables.begin(), claim.variables.end(), name);
        if (at == claim.variables.end()) throw std::invalid_argument("Ordered word uses an undeclared variable.");
        claim.nodes.push_back({static_cast<unsigned>(1 + (at - claim.variables.begin())),0,0});
    } else {
        if (node.value("operation", "") != std::string_view("*"))
            throw std::invalid_argument("A monomial tree can contain only ordered multiplication.");
        const auto a = appendWord(claim, node.at("left"));
        const auto b = appendWord(claim, node.at("right"));
        claim.nodes.push_back({0,a,b});
    }
    if (claim.nodes.size() > nodeLimit) throw std::invalid_argument("The ordered claim exceeds its node limit.");
    return static_cast<unsigned>(claim.nodes.size());
}

Json payload(const Claim& claim) {
    Json nodes = Json::array(), terms = Json::array(), basis = Json::array();
    for (unsigned i = 0; i < claim.dimension(); ++i) basis.push_back(basisNames[i]);
    for (const auto& node : claim.nodes) {
        if (node.variable) nodes.push_back({{"op","var"},{"variable",node.variable}});
        else nodes.push_back({{"op","mul"},{"left",node.left},{"right",node.right}});
    }
    for (const auto& term : claim.terms) terms.push_back({{"coefficient",term.coefficient},{"root",term.root}});
    const bool h = claim.algebra == "quaternion";
    return {{"format","StudioOrderedIdentity"},{"version",1},{"algebra",claim.algebra},
        {"basis",basis},{"field",h?"Q":"Q(sqrt(2))"},{"gamma",h?Json():Json(1)},
        {"table_id",h?"Studio/Hamilton/scalar-first-ijk/v1":"Studio/A_gamma_v1/gamma=1/1ijkell/v1"},
        {"degree",claim.degree},{"variables",claim.variables},{"nodes",std::move(nodes)},{"terms",std::move(terms)}};
}

std::vector<std::string> rendered(const Claim& claim, const std::vector<std::string>& variables) {
    std::vector<std::string> words;
    for (const auto& node : claim.nodes) {
        if (node.variable) words.push_back(variables.at(node.variable - 1));
        else words.push_back("(" + words.at(node.left - 1) + "*" + words.at(node.right - 1) + ")");
    }
    return words;
}

std::string polynomial(const Claim& claim, const std::vector<std::string>& variables) {
    const auto words = rendered(claim, variables);
    std::string result;
    for (const auto& term : claim.terms) {
        if (!result.empty()) result += '+';
        result += "(" + term.coefficient + ")*" + words.at(term.root - 1);
    }
    if (result.size() > expressionLimit) throw std::invalid_argument("Exact expression exceeds the pilot text budget.");
    return result;
}

void checkpoint(const VerifyOptions& options, std::size_t work = 1) {
    if (options.cancelled && options.cancelled->load(std::memory_order_relaxed))
        throw std::runtime_error("Ordered identity verification cancelled.");
    if (options.charge) options.charge(work);
}

std::vector<Exact> quaternionResidual(const Claim& claim, const std::vector<unsigned>& basis) {
    // Hamilton's immutable native table has integer entries. Require the
    // documented integral coefficients before lifting into exact rationals.
    static const auto h = algebra::universal::builtin("quaternion");
    using H = std::array<Rational, 4>;
    static const auto constants = [] {
        std::array<std::array<std::array<int, 4>, 4>, 4> table{};
        for (unsigned i = 0; i < 4; ++i) for (unsigned j = 0; j < 4; ++j)
            for (unsigned k = 0; k < 4; ++k) {
                const auto c = h->coefficient(i,j,k);
                if (c != -1 && c != 0 && c != 1) throw std::logic_error("Hamilton rational table is inconsistent.");
                table[i][j][k] = static_cast<int>(c);
            }
        return table;
    }();
    std::vector<H> values;
    for (const auto& node : claim.nodes) {
        H out{};
        if (node.variable) out.at(basis.at(node.variable - 1) - 1) = 1;
        else {
            const auto& a = values.at(node.left - 1);
            const auto& b = values.at(node.right - 1);
            for (unsigned i = 0; i < 4; ++i) if (a[i] != 0)
                for (unsigned j = 0; j < 4; ++j) if (b[j] != 0)
                    for (unsigned k = 0; k < 4; ++k) if (constants[i][j][k])
                        out[k] += a[i] * b[j] * constants[i][j][k];
        }
        values.push_back(std::move(out));
    }
    std::vector<Exact> residual(4);
    for (const auto& term : claim.terms) {
        const auto scale = rational(term.coefficient);
        for (unsigned k = 0; k < 4; ++k) residual[k][0] += scale * values[term.root - 1][k];
    }
    return residual;
}

Exact radicalLine(std::string_view line) {
    Exact out{};
    if (line == "0") return out;
    if (!line.starts_with('(') || !line.ends_with(')'))
        throw std::runtime_error("Unexpected exact coefficient representation.");
    line.remove_prefix(1);
    line.remove_suffix(1);
    while (!line.empty()) {
        if (!line.starts_with('(')) throw std::runtime_error("Malformed exact radical coefficient.");
        const auto end = line.find(')');
        if (end == line.npos) throw std::runtime_error("Unclosed exact coefficient.");
        const auto value = rational(line.substr(1,end-1));
        line.remove_prefix(end+1);
        constexpr std::string_view radical = "*sqrt(2)";
        if (line.starts_with(radical)) { out[1] += value; line.remove_prefix(radical.size()); }
        else out[0] += value;
        if (!line.empty()) {
            if (!line.starts_with('+') || line.size() == 1) throw std::runtime_error("Unsupported exact radical coefficient.");
            line.remove_prefix(1);
        }
    }
    return out;
}

symbolic::Result pentResidual(const Claim& claim, const VerifyOptions& options, const std::vector<unsigned>& basis) {
    std::vector<std::string> bindings = claim.variables;
    std::string symbols;
    if (basis.empty()) {
        for (const auto& variable : bindings) {
            if (!symbols.empty()) symbols += ',';
            symbols += variable;
        }
    } else for (std::size_t i = 0; i < bindings.size(); ++i) bindings[i] = basisNames[basis[i]-1];
    symbolic::PentModule module(options.modules);
    return module.execute(PENTA_PENT_EXPAND,polynomial(claim,bindings),{},symbols,"1",{},{},{},
                          200000,options.cancelled,options.charge);
}

std::vector<Exact> pentCoordinates(std::string_view raw) {
    std::vector<Exact> out;
    while (!raw.empty()) {
        const auto at = raw.find('\n');
        out.push_back(radicalLine(raw.substr(0,at)));
        if (at == raw.npos) break;
        raw.remove_prefix(at+1);
    }
    if (out.size()!=5) throw std::runtime_error("Unexpected Pentarnion coordinate count.");
    return out;
}

bool nonzero(const std::vector<Exact>& residual) {
    return std::any_of(residual.begin(),residual.end(),[](const auto& c){return c[0] != 0 || c[1] != 0;});
}

Json residualJson(const std::vector<Exact>& residual) {
    Json out = Json::array();
    for (const auto& cell : residual) out.push_back({text(cell[0]),text(cell[1])});
    return out;
}
}

Claim fromWords(std::string_view algebra, unsigned variables,
                const std::vector<std::pair<std::string,std::string>>& terms) {
    Claim result;
    result.algebra = algebraName(algebra);
    if (!variables || variables > variableNames.size()) throw std::invalid_argument("Unsupported ordered variable count.");
    for (unsigned i=0; i<variables; ++i) result.variables.emplace_back(variableNames[i]);
    for (const auto& [coefficient, word] : terms)
        result.terms.push_back({coefficient, appendWord(result, symbolic::rewrite::PatternParser(word).parse())});
    checkStructure(result);
    return result;
}

Json envelope(const Claim& claim) {
    auto result = payload(claim);
    result["claim_id"] = ode::detail::sha256(result.dump());
    return result;
}

Claim readClaim(const Json& document) {
    Claim result;
    result.algebra = algebraName(document.at("algebra").get<std::string>());
    result.degree = index(document.at("degree"),5,"Invalid homogeneous polynomial degree.");
    const auto& vars = document.at("variables");
    const auto& nodes = document.at("nodes");
    const auto& terms = document.at("terms");
    if (!vars.is_array() || vars.empty() || vars.size()>variableNames.size() ||
        !nodes.is_array() || nodes.empty() || nodes.size()>nodeLimit ||
        !terms.is_array() || terms.empty() || terms.size()>termLimit)
        throw std::invalid_argument("Invalid ordered evidence layout.");
    for (std::size_t i=0;i<vars.size();++i) {
        if (vars.at(i)!=variableNames[i]) throw std::invalid_argument("Unsupported or reordered mathematical variable names.");
        result.variables.emplace_back(variableNames[i]);
    }
    for (const auto& node : nodes) {
        const auto prior = static_cast<unsigned>(result.nodes.size());
        if (node.at("op") == "var" && node.size()==2)
            result.nodes.push_back({index(node.at("variable"),static_cast<unsigned>(vars.size()),"Invalid ordered variable index."),0,0});
        else if (node.at("op")=="mul" && node.size()==3)
            result.nodes.push_back({0,index(node.at("left"),prior,"The left child must precede its parent."),
                                     index(node.at("right"),prior,"The right child must precede its parent.")});
        else throw std::invalid_argument("Invalid ordered evidence node arity.");
    }
    for (const auto& term : terms) {
        if (term.size()!=2) throw std::invalid_argument("Invalid signed term entry.");
        result.terms.push_back({term.at("coefficient").get<std::string>(),
                                index(term.at("root"),static_cast<unsigned>(nodes.size()),"Invalid ordered root.")});
    }
    checkStructure(result);
    const auto trusted = envelope(result);
    for (auto it = trusted.begin(); it != trusted.end(); ++it)
        if (!document.contains(it.key()) || document.at(it.key()) != it.value())
            throw std::invalid_argument("The stored claim, basis, table, field or identifier is inconsistent with its exact contents.");
    return result;
}

bool multilinear(const Claim& claim) {
    if (claim.degree != claim.variables.size()) return false;
    const auto count = occurrences(claim);
    return std::all_of(claim.terms.begin(),claim.terms.end(),[&](const auto& term) {
        const auto& r = count.at(term.root-1);
        return std::all_of(r.begin(),r.begin()+claim.variables.size(),[](auto n){return n==1;});
    });
}

std::string wordText(const Claim& claim) { return polynomial(claim,claim.variables)+" = 0"; }

Json verify(const Claim& claim, const VerifyOptions& options) {
    Json evidence = envelope(claim);
    Json verdict{{"status","unresolved"},{"reason",""},{"work",0},{"basis_tuples",0},
                 {"witness",Json::array()},{"residual",Json::array()}};
    const auto conclude = [&](std::string_view status, std::string_view reason) {
        verdict["status"] = status;
        verdict["reason"] = reason;
        evidence["exact"] = verdict;
        return evidence;
    };
    const auto evaluatePent=[&](const std::vector<unsigned>& basis)->std::optional<symbolic::Result> {
        try {return pentResidual(claim,options,basis);}
        catch(const symbolic::Error& error) {
            if(error.status!=PENTA_PENT_SYMBOLIC_LIMIT)throw;
            return std::nullopt;
        }
    };
    const bool eligible = multilinear(claim), h = claim.algebra=="quaternion";
    if (!eligible && options.witness.empty()) {
        if (!options.expandRepeated) return conclude("unresolved","A monomial is not linear in every specified input.");
        if (!h) {
            checkpoint(options);
            const auto result = evaluatePent({});
            if(!result)return conclude("unresolved","Exact polynomial expansion exceeded the per-expression work or output limit.");
            verdict["work"] = result->workUnits;
            if (result->text=="0\n0\n0\n0\n0")
                return conclude("proven","Every exact real coordinate polynomial is zero after expansion in Q(sqrt(2)).");
        }
        // A nonzero basis substitution still disproves a polynomial without a
        // multilinearity hypothesis. A zero search does not prove such a claim.
    }
    std::vector<unsigned> basis(claim.variables.size(),1);
    if (!options.witness.empty()) {
        basis = options.witness;
        if (basis.size()!=claim.variables.size() || std::any_of(basis.begin(),basis.end(),[&](auto n){
            return n<1 || n>claim.dimension();
        })) throw std::invalid_argument("Witness indices must be in the declared one-based basis.");
    }
    auto tuples = std::size_t{1};
    for (unsigned n : basis) { (void)n; tuples *= claim.dimension(); }
    const auto limit = options.witness.empty() ? std::min(tuples,options.tupleLimit) : std::size_t{1};
    for (std::size_t row=0;row<limit;++row) {
        checkpoint(options);
        std::vector<Exact> residual;
        auto work = verdict["work"].get<std::size_t>();
        if (h) {
            residual = quaternionResidual(claim,basis);
            work += claim.nodes.size() + claim.terms.size();
        } else {
            const auto result = evaluatePent(basis);
            if(!result)return conclude("unresolved","Exact basis evaluation exceeded the per-expression work or output limit.");
            residual = pentCoordinates(result->text);
            work += result->workUnits;
        }
        verdict["work"] = work;
        verdict["basis_tuples"] = row+1;
        if (nonzero(residual)) {
            verdict["witness"] = basis;
            verdict["residual"] = residualJson(residual);
            return conclude("disproved","One exact nonzero ordered basis substitution disproves the universal equality.");
        }
        for (auto i=basis.size();i-- > 0;) {
            if (++basis[i] <= claim.dimension()) break;
            basis[i] = 1;
        }
    }
    if (options.witness.empty() && eligible && limit==tuples)
        return conclude("proven","Every ordered basis tuple has zero residual, and every monomial is linear in each declared variable.");
    return conclude("unresolved",options.witness.empty()?"The bounded basis search is incomplete.":"The supplied witness has exactly zero residual.");
}
}

