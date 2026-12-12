// Included after the exact rational differential helpers.
namespace trajectory_identifiability {

using Polynomials = std::vector<Polynomial>;
using Fractions = std::vector<Ring::Fraction>;

std::vector<std::string> symbols(const Json& request, const char* name) {
    return request.value(name, std::vector<std::string>{});
}

Polynomial restrictNonzero(Ring& ring, const Polynomial& value) {
    Monomial inverse{};
    inverse[0] = 1;
    auto result = ring.constant(-1);
    ring.addScaled(result, value, inverse, 1);
    return result;
}

Polynomial monomialVariable(Ring& ring, std::size_t coordinate) {
    Monomial power{};
    power.at(coordinate) = 1;
    auto value = ring.zero();
    ring.addTerm(value, power, 1);
    return value;
}

bool usesPrefix(const Polynomial& polynomial, std::size_t end) {
    for (std::size_t coordinate = 0; coordinate < end; ++coordinate)
        if (differential_elimination::usesCoordinate(polynomial, coordinate)) return true;
    return false;
}

Polynomial difference(Ring& ring, Polynomial left, const Polynomial& right) {
    ring.addScaled(left, right, {}, -1);
    return left;
}

Ring::Fraction readFraction(Ring& ring, const Json& expression) {
    auto fraction = ring.fraction(ring.graph(expression));
    if (fraction.denominator.empty()) throw Error(2, "A trajectory expression has a zero denominator.");
    if (degree(fraction.denominator.rbegin()->first) == 0) {
        fraction.numerator = ring.exactQuotient(std::move(fraction.numerator), fraction.denominator);
        fraction.denominator = ring.constant(1);
    }
    differential_elimination::checkJetBudget(fraction.numerator);
    differential_elimination::checkJetBudget(fraction.denominator);
    return fraction;
}

Polynomial readPolynomial(Ring& ring, const Json& expression) {
    auto fraction = readFraction(ring, expression);
    if (fraction.denominator != ring.constant(1))
        throw Error(1, "Initial and invariant input equalities must be rational-coefficient polynomials.");
    return std::move(fraction.numerator);
}

Rational constantValue(Ring& ring, const Json& expression) {
    const auto value = readPolynomial(ring, expression);
    if (value.empty()) return 0;
    if (degree(value.rbegin()->first) != 0)
        throw Error(1, "Initial values and a supplied witness require exact rational constants.");
    return value.rbegin()->second;
}

Polynomial lift(Ring& target, const Polynomial& source, const std::vector<std::size_t>& mapping) {
    auto result = target.zero();
    for (const auto& [exponents, coefficient] : source) {
        Monomial powers{};
        for (std::size_t i = 0; i < mapping.size(); ++i) {
            if (!exponents[i]) continue;
            if (mapping[i] >= target.ids.size())
                throw Error(4, "A trajectory polynomial retained an eliminated coordinate.");
            powers[mapping[i]] = exponents[i];
        }
        target.addTerm(result, powers, coefficient);
    }
    return result;
}

Polynomial lie(Ring& ring, const Polynomials& rates, const Polynomial& value) {
    auto result = ring.zero();
    for (std::size_t i = 0; i < rates.size(); ++i) {
        if (rates[i].empty() || !differential_elimination::usesCoordinate(value, i)) continue;
        ring.addScaled(result, ring.multiply(rates[i], ring.derivative(value, i)), {}, 1);
    }
    differential_elimination::checkJetBudget(result);
    return result;
}

Polynomials scaleRates(Ring& ring, const Fractions& rates, const Polynomial& multiplier) {
    Polynomials result;
    result.reserve(rates.size());
    for (const auto& rate : rates) {
        const auto quotient = ring.exactQuotient(multiplier, rate.denominator);
        result.push_back(ring.multiply(quotient, rate.numerator));
        differential_elimination::checkJetBudget(result.back());
    }
    return result;
}

bool contains(Ring& ring, const Polynomials& basis, const Polynomial& polynomial) {
    const auto division = ring.divide(polynomial, basis);
    if (!division.remainder.empty()) return false;
    verifyCombination(ring, polynomial, division.remainder, basis, division.quotients);
    return true;
}

bool isUnitIdeal(Ring& ring, const Polynomials& basis) {
    const auto one = ring.constant(1);
    return std::any_of(basis.begin(), basis.end(),
        [&one](const auto& generator) { return generator == one; });
}

// If a relation factors as (left - right) times a quadratic with fixed sign
// away from the diagonal, there cannot be a distinct real pair on this relation.
bool realQuadraticSeparation(Ring& ring, const Polynomials& basis, const Polynomial& delta,
                             std::size_t left, std::size_t right) {
    for (const auto& relation : basis) {
        if (degree(relation.rbegin()->first) < 3) continue;
        if (!std::all_of(relation.begin(), relation.end(), [left, right](const auto& term) {
            const auto& powers = term.first;
            return degree(powers) == unsigned(powers[left] + powers[right]) && degree(powers) <= 3;
        })) continue;
        auto factors = ring.divide(relation, {delta});
        if (!factors.remainder.empty()) continue;
        const auto& quadratic = factors.quotients.front();
        const auto coefficient = [&](unsigned x, unsigned y) -> Rational {
            Monomial powers{};
            powers[left] = static_cast<std::uint8_t>(x);
            powers[right] = static_cast<std::uint8_t>(y);
            const auto it = quadratic.find(powers);
            return it == quadratic.end() ? Rational(0) : it->second;
        };
        const Rational sign = coefficient(2, 0) < 0 ? -1 : 1;
        const Rational a = sign * coefficient(2, 0), b = sign * coefficient(1, 1) / 2,
            c = sign * coefficient(0, 2);
        const Rational determinant = a * c - b * b;
        if (a <= 0 || determinant <= 0) continue;
        const Rational linearX = sign * coefficient(1, 0), linearY = sign * coefficient(0, 1);
        const Rational minimumX = (b * linearY - c * linearX) / (2 * determinant);
        const Rational minimumY = (b * linearX - a * linearY) / (2 * determinant);
        const Rational minimum = sign * coefficient(0, 0) + (linearX * minimumX + linearY * minimumY) / 2;
        if (minimum > 0 || (minimum == 0 && minimumX == minimumY)) {
            verifyCombination(ring, relation, factors.remainder, {delta}, factors.quotients);
            return true;
        }
    }
    return false;
}

void appendDistinct(Polynomials& generators, Polynomial polynomial) {
    if (polynomial.empty() || std::find(generators.begin(), generators.end(), polynomial) != generators.end()) return;
    if (generators.size() + 1 >= maxBasis)
        throw Error(7, "The trajectory relation exceeded its working generator limit.");
    generators.push_back(std::move(polynomial));
}

struct SourceLayout {
    std::vector<std::string> states, parameters, inputs, coordinates;
    std::string time;
    std::size_t unknowns = 0;

    explicit SourceLayout(const Json& request)
        : states(symbols(request, "variables")), parameters(symbols(request, "parameters")),
          inputs(symbols(request, "inputs")), coordinates(states), time(request.value("time", std::string{})) {
        coordinates.insert(coordinates.end(), parameters.begin(), parameters.end());
        unknowns = coordinates.size();
        coordinates.insert(coordinates.end(), inputs.begin(), inputs.end());
        if (!time.empty()) coordinates.push_back(time);
        if (states.empty() || coordinates.size() > maxVariables ||
            std::set<std::string>(coordinates.begin(), coordinates.end()).size() != coordinates.size())
            throw Error(1, "Supply distinct declared state, parameter, input and optional clock symbols.");
    }
};

struct PairLayout {
    std::vector<std::string> coordinates;
    std::vector<std::size_t> left, right;
    std::size_t projectStart;

    PairLayout(const SourceLayout& source, const std::vector<std::string>& replica) {
        if (replica.size() != source.unknowns)
            throw Error(1, "The replica column must list one distinct copy symbol per state and parameter.");
        std::set<std::string> used(source.coordinates.begin(), source.coordinates.end());
        for (const auto& coordinate : replica)
            if (!used.insert(coordinate).second)
                throw Error(1, "Every replica symbol must differ from all source and other replica symbols.");
        std::string localizer = "trajectory_localizer";
        while (used.contains(localizer)) localizer += "_";
        coordinates.push_back(std::move(localizer));
        left.resize(source.coordinates.size());
        right.resize(left.size());
        const auto appendPair = [&](std::size_t index) {
            left[index] = coordinates.size();
            coordinates.push_back(source.coordinates[index]);
            right[index] = coordinates.size();
            coordinates.push_back(replica[index]);
        };
        for (std::size_t i = 0; i < source.states.size(); ++i) appendPair(i);
        for (std::size_t i = source.unknowns; i < source.coordinates.size(); ++i) {
            left[i] = right[i] = coordinates.size();
            coordinates.push_back(source.coordinates[i]);
        }
        projectStart = coordinates.size();
        for (std::size_t i = source.states.size(); i < source.unknowns; ++i) appendPair(i);
        if (coordinates.size() > maxVariables)
            throw Error(1, "Paired trajectory analysis allows at most seven coordinates across both copies and their shared input/clock.");
    }
};

#include "symbolic_implicit_input_law.inc"

struct KnownLaw {
    Fractions rates;
    Polynomials invariants, initialEquations;
    std::vector<std::optional<Rational>> fixed;
    std::optional<implicit_input::Certificate> implicit;

    KnownLaw(Ring& base, const SourceLayout& layout, const Json& request, bool fixDefaultClock = true)
        : rates(layout.coordinates.size(), {base.zero(), base.constant(1)}), fixed(layout.coordinates.size()) {
        const bool wantsImplicit = request.contains("input_derivatives") || request.contains("input_residuals") ||
            request.contains("input_branch") || request.contains("input_index_depth");
        const auto entries = request.value("input_law", Json::array());
        if (wantsImplicit && (request.contains("input_law") || !request.contains("input_derivatives")))
            throw Error(1, "Use either explicit input_law or an implicit law with input_derivatives and residuals or constraints.");
        if (!wantsImplicit && (!entries.is_array() || entries.size() != layout.inputs.size()))
            throw Error(1, "Provide one exact rational derivative for each known input in input_law.");
        const auto requireKnown = [&](const Ring::Fraction& fraction) {
            if (usesPrefix(fraction.numerator, layout.unknowns) || usesPrefix(fraction.denominator, layout.unknowns))
                throw Error(1, "A known input law and its source guards may depend only on known inputs and the clock.");
        };
        const auto previouslyKnownConditions = base.context.conditions().size();
        for (std::size_t i = 0; i < entries.size(); ++i) {
            const auto index = layout.unknowns + i;
            rates[index] = readFraction(base, entries[i]);
            requireKnown(rates[index]);
        }
        if (!layout.time.empty()) {
            rates.back().numerator = base.constant(1);
            if (request.contains("time_initial")) fixed.back() = constantValue(base, request.at("time_initial"));
            else if (fixDefaultClock) fixed.back() = Rational(0);
        } else if (request.contains("time_initial")) {
            throw Error(1, "time_initial requires a declared clock.");
        }
        if (request.contains("input_initial")) {
            const auto& values = request.at("input_initial");
            if (!values.is_array() || layout.inputs.empty() || values.size() != layout.inputs.size())
                throw Error(1, "Provide one exact fixed initial value per known input.");
            for (std::size_t i = 0; i < values.size(); ++i)
                fixed[layout.unknowns + i] = constantValue(base, values[i]);
        }
        for (std::size_t i = layout.unknowns; i < fixed.size(); ++i)
            if (fixed[i]) initialEquations.push_back(difference(base, monomialVariable(base, i), base.constant(*fixed[i])));

        const auto constraints = request.value("input_constraints", Json::array());
        if (!constraints.is_array() || constraints.size() > 8 || (!constraints.empty() && layout.inputs.empty()))
            throw Error(1, "Supply up to eight invariant polynomial equalities for declared inputs.");
        for (const auto& entry : constraints) {
            auto polynomial = readPolynomial(base, entry);
            if (usesPrefix(polynomial, layout.unknowns))
                throw Error(1, "An input constraint may depend only on known inputs and the clock.");
            appendDistinct(invariants, std::move(polynomial));
        }
        const auto newlyKnownConditions = base.context.conditions();
        for (std::size_t i = previouslyKnownConditions; i < newlyKnownConditions.size(); ++i)
            requireKnown(base.fraction(expressionGraph(base.context, newlyKnownConditions[i].expression)));
        for (const auto& name : {"input_law_conditions", "input_constraint_conditions"})
            if (request.contains(name)) {
                const auto& conditions = request.at(name);
                if (!conditions.is_array() || conditions.size() > 1024)
                    throw Error(1, "Invalid known input source guards.");
                for (const auto& condition : conditions)
                    requireKnown(readFraction(base, condition.at("expression")));
            }
        if (wantsImplicit) {
            implicit = implicit_input::certify(base, layout, request, invariants);
            for (std::size_t i = 0; i < implicit->rates.size(); ++i)
                rates[layout.unknowns + i] = implicit->rates[i];
        }
        if (invariants.empty()) return;
        const auto basis = groebner(base, invariants).generators;
        auto multiplier = base.constant(1);
        for (const auto& rate : rates)
            differential_elimination::retainNonzero(base, multiplier, rate.denominator);
        const auto scaled = scaleRates(base, rates, multiplier);
        for (const auto& invariant : invariants)
            if (!contains(base, basis, lie(base, scaled, invariant)))
                throw Error(1, "The input equality ideal is not verified invariant under the supplied differential law.");
    }
};

void describeInputLaw(Ring& base, const KnownLaw& known, Json& report) {
    if (!known.implicit) {
        report["input_law_status"] = "explicit_rational_or_no_inputs";
        return;
    }
    const auto& certificate = *known.implicit;
    report["input_law_status"] = certificate.suppliedBranch ? "implicit_rational_branch_certified" :
        "implicit_full_column_rank_certified";
    report["input_law_equations"] = certificate.equations;
    report["input_prolongation_rounds"]=certificate.prolongations.size();
    report["input_prolongations"]=certificate.prolongations;
    report["input_regularity_guard"] = base.source(certificate.jacobian);
    auto entries = Json::array();
    for (const auto& rate : certificate.rates)
        entries.push_back(base.context.source(base.context.div(base.expression(rate.numerator),
                                                               base.expression(rate.denominator))));
    auto conditions = certificate.conditions;
    if (certificate.guard != base.constant(1))
        conditions.push_back({{"relation", "nonzero"}, {"expression", base.source(certificate.guard)}});
    report["input_derivative_graph"] = {{"entries", std::move(entries)}, {"rows", certificate.rates.size()},
        {"columns", 1}, {"conditions", std::move(conditions)}};
}

struct Domain {
    Polynomial excluded;
    Polynomials positive;

    explicit Domain(Ring& base) : excluded(base.constant(1)) {}

    void retain(Ring& base, const Polynomial& value) {
        differential_elimination::retainNonzero(base, excluded, value);
    }

    void readConditions(Ring& base) {
        const auto conditions = base.context.conditions();
        for (const auto& condition : conditions) {
            if (condition.relation != "nonzero" && condition.relation != "positive")
                throw Error(1, "Trajectory certificates accept only rational nonzero and positive source guards.");
            const auto predicate = base.fraction(expressionGraph(base.context, condition.expression));
            retain(base, predicate.denominator);
            retain(base, predicate.numerator);
            if (condition.relation == "positive")
                positive.push_back(base.multiply(predicate.numerator, predicate.denominator));
        }
        if (base.context.approximate() || base.context.complex())
            throw Error(1, "Trajectory certificates require exact real rational source.");
    }
};

struct JetIdeal {
    Polynomials generators;
    std::size_t order = 0;
    bool closed = false;
};

JetIdeal prolong(Ring& ring, const Polynomials& rates, Polynomials invariants,
                 Polynomials differences, std::size_t maxOrder) {
    for (std::size_t order = 0;; ++order) {
        const auto basis = groebner(ring, invariants).generators;
        const auto size = invariants.size();
        for (const auto& derivative : differences)
            if (!contains(ring, basis, derivative)) appendDistinct(invariants, derivative);
        if (size == invariants.size()) return {std::move(invariants), order, true};
        if (order == maxOrder) return {std::move(invariants), order, false};
        for (auto& value : differences) value = lie(ring, rates, value);
    }
}

Rational evaluate(Ring& ring, const Polynomial& value, const std::vector<Rational>& point) {
    Rational result = 0;
    for (const auto& [exponents, coefficient] : value) {
        ring.context.tick();
        auto term = coefficient;
        for (std::size_t i = 0; i < point.size(); ++i)
            for (unsigned power = 0; power < exponents[i]; ++power) {
                term *= point[i];
                checkCoefficient(term);
            }
        result += term;
        checkCoefficient(result);
    }
    return result;
}

struct Witness {
    std::string status = "not_supplied";
    std::vector<Rational> point;
    bool accepted() const { return status == "verified_trajectory_pair"; }
};

bool verifyInitialPoint(Ring& base, const Domain& domain, const KnownLaw& law,
                        const Polynomials& initialEquations) {
    std::vector<Rational> point;
    point.reserve(law.fixed.size());
    for (const auto& coordinate : law.fixed) point.push_back(coordinate.value_or(Rational(0)));
    if (evaluate(base, domain.excluded, point) == 0) return false;
    for (const auto& predicate : domain.positive)
        if (evaluate(base, predicate, point) <= 0) return false;
    for (const auto* equations : {&initialEquations, &law.invariants})
        for (const auto& equation : *equations)
            if (evaluate(base, equation, point) != 0) return false;
    return true;
}

Witness verifyWitness(Ring& base, Ring& pair, const SourceLayout& source, const PairLayout& layout,
                      const Domain& domain, const Polynomial& excluded, const JetIdeal& jets,
                      const Polynomials& equations, const Json& supplied) {
    if (!supplied.is_array() || supplied.size() != 2 * source.coordinates.size())
        throw Error(1, "Witness requires two rows ordered as states, parameters, known inputs and clock.");
    Witness witness{"verified_trajectory_pair", std::vector<Rational>(layout.coordinates.size())};
    const auto count = source.coordinates.size();
    for (std::size_t i = 0; i < count; ++i) {
        const auto left = constantValue(base, supplied[i]);
        const auto right = constantValue(base, supplied[count + i]);
        if (layout.left[i] == layout.right[i] && left != right) return {"different_known_initial_values", {}};
        witness.point[layout.left[i]] = left;
        witness.point[layout.right[i]] = right;
    }
    if (evaluate(pair, excluded, witness.point) == 0) return {"excluded_point", {}};
    for (const auto& positive : domain.positive)
        for (const auto* mapping : {&layout.left, &layout.right})
            if (evaluate(pair, lift(pair, positive, *mapping), witness.point) <= 0) return {"source_sign_guard_failed", {}};
    for (const auto& equation : equations)
        if (evaluate(pair, equation, witness.point) != 0) return {"equations_failed", {}};
    if (!jets.closed) return {"finite_jets_only", {}};
    return witness;
}

Json exactSignExclusion(Ring& ring,const Polynomials& basis,std::span<const Polynomial> positive) {
    if(positive.empty()||positive.size()>16)return nullptr;
    Json tests=Json::array(), representatives=Json::array();
    for(const auto& guard:positive) {
        auto divided=ring.divide(guard,basis);
        verifyCombination(ring,guard,divided.remainder,basis,divided.quotients);
        const auto reduced=ring.source(divided.remainder);
        representatives.push_back({{"source",ring.source(guard)},{"normal_form",reduced}});
        tests.push_back({{"op","gt"},{"slot",{{"entry",reduced},{"guards",Json::array()}}}});
    }
    const auto condition=tests.size()==1?tests.front():Json{{"op","and"},{"operands",std::move(tests)}};
    std::size_t work=0;
    ScalarContext real(false,[&](std::size_t amount) {
        if(amount>60'000-work)throw Error(7,"Real trajectory sign check reached its work allowance.");
        work+=amount;
        ring.context.tick(amount);
    });
    try {
        const auto result=feasibility::assess(real,{{"condition",condition}});
        if(result.value("status",std::string{})!="contradictory")return nullptr;
        return {{"coverage",result.at("coverage")},{"evidence",result.at("evidence")},
                {"representatives",std::move(representatives)},{"sign_cells",result.at("cells")}};
    } catch(const Error& failure) {
        if(failure.status==7)return nullptr;
        throw;
    }
}

Json exactCoincidenceProjection(Ring& ring,const Polynomials& consequences,
                                const Polynomials& positive,const Polynomial& parameterDifference) {
    std::vector<bool> retained(ring.ids.size());
    for(std::size_t j=1;j<ring.ids.size();++j)
        retained[j]=differential_elimination::usesCoordinate(parameterDifference,j);
    const auto supported=[&](const Polynomial& p) {
        for(std::size_t j=0;j<retained.size();++j)
            if(!retained[j]&&differential_elimination::usesCoordinate(p,j))return false;
        return true;
    };
    Json atoms=Json::array(),certificate=Json::array();
    const auto append=[&](const Polynomial& p,const char* relation) {
        if(atoms.size()>=18)return;
        const auto source=ring.source(p);
        const Json entry={{"expression",source},{"relation",relation}};
        if(std::ranges::find(certificate,entry)!=certificate.end())return;
        atoms.push_back({{"op",relation},{"slot",{{"entry",source},{"guards",Json::array()}}}});
        certificate.push_back(entry);
    };
    append(parameterDifference,"ne");
    for(const auto& equation:consequences) {
        if(!supported(equation))continue;
        append(equation,"eq");
    }
    for(const auto& guard:positive) {
        auto reduced=ring.divide(guard,consequences);
        if(!supported(reduced.remainder))continue;
        verifyCombination(ring,guard,reduced.remainder,consequences,reduced.quotients);
        append(reduced.remainder,"gt");
    }
    if(atoms.size()==1)return nullptr;
    std::size_t work=0;
    ScalarContext real(false,[&](std::size_t amount) {
        if(amount>175'000-work)throw Error(7,"Exact trajectory projection reached its sign-cell budget.");
        work+=amount;
        ring.context.tick(amount);
    });
    try {
        const auto result=feasibility::assess(real,{{"condition",{{"op","and"},{"operands",std::move(atoms)}}}});
        if(result.value("status",std::string{})!="contradictory")return nullptr;
        return {{"coverage",result.at("coverage")},{"evidence",result.at("evidence")},
            {"parameter_conditions",std::move(certificate)},{"sign_cells",result.at("cells")}};
    } catch(const Error& failure) {
        if(failure.status==7)return nullptr;
        throw;
    }
}

struct WitnessSearch {
    std::size_t tested=0;
    std::vector<std::vector<Rational>> points;
};

WitnessSearch searchWitnesses(Ring& pair,const SourceLayout& source,const PairLayout& layout,
                              const KnownLaw& known,const Polynomials& positive,
                              const Polynomial& excluded,const Polynomials& equations,
                              std::span<const Rational> grid,std::size_t budget) {
    WitnessSearch result{0,std::vector<std::vector<Rational>>(source.parameters.size())};
    if(!budget)return result;
    std::vector<Rational> coordinates(layout.coordinates.size());
    std::vector<std::size_t> varying;
    constexpr std::size_t auxiliary=0;
    std::vector<bool> fixed(coordinates.size());
    fixed[auxiliary]=true;
    for(std::size_t j=0;j<known.fixed.size();++j) {
        if(!known.fixed[j])continue;
        fixed[layout.left[j]]=fixed[layout.right[j]]=true;
        coordinates[layout.left[j]]=coordinates[layout.right[j]]=*known.fixed[j];
    }
    for(std::size_t i=1;i<coordinates.size();++i)if(!fixed[i])varying.push_back(i);
    const auto examine=[&] {
        ++result.tested;
        bool actionable=false;
        for(std::size_t k=0;k<result.points.size();++k) {
            const auto j=source.states.size()+k;
            if(coordinates[layout.left[j]]!=coordinates[layout.right[j]]&&result.points[k].empty())
                actionable=true;
        }
        if(!actionable||evaluate(pair,excluded,coordinates)==0)return;
        for(const auto& guard:positive)if(evaluate(pair,guard,coordinates)<=0)return;
        for(const auto& equation:equations)if(evaluate(pair,equation,coordinates)!=0)return;
        for(std::size_t k=0;k<result.points.size();++k) {
            const auto j=source.states.size()+k;
            if(coordinates[layout.left[j]]!=coordinates[layout.right[j]]&&result.points[k].empty())
                result.points[k]=coordinates;
        }
    };
    const auto traverse=[&](const auto& self,std::size_t depth) -> void {
        if(result.tested>=budget||std::ranges::all_of(result.points,[](const auto& p){return !p.empty();}))return;
        if(depth==varying.size()) {
            examine();
            return;
        }
        for(const auto& value:grid) {
            coordinates[varying[depth]]=value;
            self(self,depth+1);
            if(result.tested>=budget)break;
        }
    };
    traverse(traverse,0);
    return result;
}

Json encodeWitness(const SourceLayout& source,const PairLayout& layout,const std::vector<Rational>& values) {
    Json rows=Json::array();
    for(const auto* mapping:{&layout.left,&layout.right}) {
        auto row=Json::array();
        for(std::size_t j=0;j<source.coordinates.size();++j)row.push_back(values[(*mapping)[j]].str());
        rows.push_back(std::move(row));
    }
    return rows;
}

Json analyze(ScalarContext& context, const Json& request) {
    const SourceLayout source(request);
    if (source.parameters.empty())
        throw Error(1, "Global parameter identifiability needs at least one declared unknown parameter.");
    const PairLayout layout(source, symbols(request, "replica"));
    const auto maxOrder = request.value("max_order", 8);
    const auto realProjection=request.value("real_projection",0);
    if(realProjection<0||realProjection>1)throw Error(1,"real_projection must be 0 or 1.");
    const auto& entries = request.at("entries");
    if (maxOrder < 0 || maxOrder > 8 || !entries.is_array() ||
        entries.size() <= source.states.size() || entries.size() > source.states.size() + 4)
        throw Error(1, "Supply 1..4 observation formulas and max_order in 0..8.");

    Ring base(context, {{"variables", source.coordinates}, {"order", "lex"}});
    Ring pair(context, {{"variables", layout.coordinates}, {"order", "lex"}});
    KnownLaw known(base, source, request);
    for (std::size_t i = 0; i < source.states.size(); ++i) known.rates[i] = readFraction(base, entries[i]);

    Domain domain(base);
    if (known.implicit) domain.retain(base, known.implicit->guard);
    Fractions observations;
    for (std::size_t i = source.states.size(); i < entries.size(); ++i) {
        observations.push_back(readFraction(base, entries[i]));
        domain.retain(base, observations.back().denominator);
    }
    for (const auto& rate : known.rates) domain.retain(base, rate.denominator);

    const auto initial = request.value("initial_equalities", Json::array());
    const auto exclusions = request.value("initial_nonzero", Json::array());
    const auto positives=request.value("initial_positive",Json::array());
    if (!initial.is_array() || initial.size() > 8 || !exclusions.is_array() || exclusions.size() > 8 ||
        !positives.is_array() || positives.size()>8)
        throw Error(1, "Supply up to eight initial equalities, polynomial exclusions and strict positivity guards in each column.");
    Polynomials initialEquations;
    for (const auto& entry : initial) appendDistinct(initialEquations, readPolynomial(base, entry));
    for (const auto& entry : exclusions) domain.retain(base, readPolynomial(base, entry));
    for(const auto& entry:positives)domain.positive.push_back(readPolynomial(base,entry));
    domain.readConditions(base);

    auto multiplier = pair.constant(1);
    Fractions rates(layout.coordinates.size(), {pair.zero(), pair.constant(1)});
    for (const auto* mapping : {&layout.left, &layout.right})
        for (std::size_t i = 0; i < known.rates.size(); ++i) {
            const auto& rate = known.rates[i];
            auto& paired = rates[(*mapping)[i]];
            paired = {lift(pair, rate.numerator, *mapping), lift(pair, rate.denominator, *mapping)};
            differential_elimination::retainNonzero(pair, multiplier, paired.denominator);
        }
    const auto scaledRates = scaleRates(pair, rates, multiplier);
    Polynomials differences, invariants;
    for (const auto& obs : observations) {
        const auto first = pair.multiply(lift(pair, obs.numerator, layout.left), lift(pair, obs.denominator, layout.right));
        const auto second = pair.multiply(lift(pair, obs.numerator, layout.right), lift(pair, obs.denominator, layout.left));
        differences.push_back(difference(pair, first, second));
        differential_elimination::checkJetBudget(differences.back());
    }
    for (const auto& invariant : known.invariants) invariants.push_back(lift(pair, invariant, layout.left));
    auto jets = prolong(pair, scaledRates, std::move(invariants), std::move(differences),
                        static_cast<std::size_t>(maxOrder));

    auto equations = jets.generators;
    for (const auto& equation : known.initialEquations) appendDistinct(equations, lift(pair, equation, layout.left));
    for (const auto& equation : initialEquations) {
        appendDistinct(equations, lift(pair, equation, layout.left));
        appendDistinct(equations, lift(pair, equation, layout.right));
    }
    auto excluded = lift(pair, domain.excluded, layout.left);
    differential_elimination::retainNonzero(pair, excluded, lift(pair, domain.excluded, layout.right));
    Witness witness;
    if (request.contains("witness"))
        witness = verifyWitness(base, pair, source, layout, domain, excluded, jets, equations, request.at("witness"));
    auto localized = equations;
    localized.push_back(restrictNonzero(pair, excluded));
    const auto coincidence = groebner(pair, localized).generators;
    Polynomials pairPositive;
    for(const auto& guard:domain.positive)
        for(const auto* map:{&layout.left,&layout.right})pairPositive.push_back(lift(pair,guard,*map));
    const bool algebraicallyEmpty=isUnitIdeal(pair,coincidence);
    const auto signEmpty=algebraicallyEmpty?Json(nullptr):exactSignExclusion(pair,coincidence,pairPositive);
    const bool domainEmpty=algebraicallyEmpty||!signEmpty.is_null();
    const auto searchBudget=request.value("witness_search",0);
    if(searchBudget<0||searchBudget>4096)
        throw Error(1,"Witness search must request from 0 to 4096 rational trial pairs.");
    std::vector<Rational> grid{0,1,-1,2,-2,Rational(1)/2,-Rational(1)/2};
    if(request.contains("witness_grid")) {
        const auto& inputGrid=request.at("witness_grid");
        if(!searchBudget||!inputGrid.is_array()||inputGrid.empty()||inputGrid.size()>12)
            throw Error(1,"A custom witness grid needs an enabled search and 1..12 exact rational values.");
        grid.clear();
        for(const auto& entry:inputGrid)grid.push_back(constantValue(base,entry));
    }
    const auto automatic=searchWitnesses(pair,source,layout,known,pairPositive,excluded,equations,grid,
        jets.closed&&!domainEmpty?static_cast<std::size_t>(searchBudget):0);
    const bool foundAutomatic=std::ranges::any_of(automatic.points,[](const auto& p){return !p.empty();});
    const bool domainNonempty = witness.accepted() || foundAutomatic ||
        (!domainEmpty && verifyInitialPoint(base, domain, known, initialEquations));

    Json parameterStatuses = Json::array();
    std::size_t identified = 0, ambiguous = 0;
    for (std::size_t i = source.states.size(); i < source.unknowns; ++i) {
        const auto delta = difference(pair, monomialVariable(pair, layout.left[i]), monomialVariable(pair, layout.right[i]));
        std::string verdict = "unresolved";
        std::string evidence;
        Json proof=nullptr;
        if (domainEmpty) verdict = "empty_admissible_domain";
        else if (witness.accepted() && evaluate(pair, delta, witness.point) != 0) {
            verdict = "global_counterexample";
            evidence = "exact_rational_pair_with_verified_all_order_output_equality";
            proof=encodeWitness(source,layout,witness.point);
            ++ambiguous;
        } else if(const auto& point=automatic.points[i-source.states.size()];!point.empty()) {
            verdict="global_counterexample";
            evidence="discovered_exact_rational_pair_with_verified_all_order_output_equality";
            proof=encodeWitness(source,layout,point);
            ++ambiguous;
        } else {
            if (contains(pair, coincidence, delta)) evidence = "parameter_difference_in_coincidence_ideal";
            else if (realQuadraticSeparation(pair, coincidence, delta, layout.left[i], layout.right[i]))
                evidence = "real_quadratic_factor_excludes_distinct_values";
            else {
                auto unequal = equations;
                unequal.push_back(restrictNonzero(pair, pair.multiply(excluded, delta)));
                const auto unequalBasis=groebner(pair,unequal).generators;
                if(isUnitIdeal(pair,unequalBasis))evidence="unequal_parameter_saturation_is_unit_ideal";
                else if(proof=exactSignExclusion(pair,unequalBasis,pairPositive);!proof.is_null())
                    evidence="exact_real_sign_exclusion_after_unequal_parameter_saturation";
                else if(realProjection&&(proof=exactCoincidenceProjection(pair,unequalBasis,pairPositive,delta),!proof.is_null()))
                    evidence="exact_empty_real_parameter_projection";
            }
            if (!evidence.empty()) {
                verdict = "globally_identifiable";
                ++identified;
            }
        }
        parameterStatuses.push_back({{"parameter",source.coordinates[i]},{"status",std::move(verdict)},
            {"evidence",std::move(evidence)},{"certificate",std::move(proof)}});
    }
    Polynomials relations;
    for (const auto& polynomial : coincidence)
        if (!usesPrefix(polynomial, layout.projectStart)) relations.push_back(polynomial);
    auto report = result(pair, relations, "algebraic_certificate_verified",
        jets.closed ? "all_orders_on_admissible_trajectory_pairs" : "finite_jet_necessary_conditions");
    report["conditions"] = Json::array();
    report.update({{"representation", "verified_trajectory_identifiability"},
        {"closure", jets.closed}, {"derivative_order", jets.order}, {"identified_parameters", identified},
        {"ambiguous_parameters", ambiguous}, {"parameter_statuses", std::move(parameterStatuses)},
        {"input_count", source.inputs.size()}, {"input_invariants", known.invariants.size()},
        {"input_convention", source.inputs.empty() ? "no_inputs" :
            request.contains("input_initial") ? "fixed_common_input_initial_values" : "all_admissible_common_input_initial_values"},
        {"domain_status", domainEmpty ? "empty_admissible_domain" :
            domainNonempty ? "real_nonemptiness_verified" : "real_nonemptiness_unclassified"},
        {"witness_status",!witness.accepted()&&foundAutomatic?"verified_trajectory_pair":witness.status},
        {"witness_trials",automatic.tested},{"domain_sign_certificate",signEmpty},
        {"localization_guard", pair.source(excluded)},
        {"outcome", domainEmpty ? "empty_admissible_domain" :
            identified == source.parameters.size() ? "global_identification_verified" :
            ambiguous > 0 ? "global_counterexample_verified" : "some_parameters_unresolved"},
        {"scope", "Global implication for real analytic trajectory germs with the same known input and clock. Unknown initial conditions may vary independently within the initial domain. The value contains algebraic projection relations, with strict source guards relaxed to their corresponding nonzero restrictions."}});
    describeInputLaw(base, known, report);
    return report;
}

Json eliminate(Ring& base, const SourceLayout& source, const Json& request) {
    const auto outputs = symbols(request, "jets");
    const auto orders = request.value("jet_columns", std::size_t{});
    const auto& entries = request.at("entries");
    if (source.inputs.empty() || orders == 0 || orders > 4 || outputs.empty() || outputs.size() % orders != 0 ||
        outputs.size() / orders > 4 || !entries.is_array() || entries.size() != source.states.size() + outputs.size() / orders)
        throw Error(1, "Supply known input laws and one output-jet row per observation, through order three.");
    KnownLaw known(base, source, request, false);
    for (std::size_t i = 0; i < source.states.size(); ++i) known.rates[i] = readFraction(base, entries[i]);
    Domain domain(base);
    if (known.implicit) domain.retain(base, known.implicit->guard);
    ParameterField field{base};
    std::vector<RationalFunction> rates;
    rates.reserve(known.rates.size());
    for (const auto& rate : known.rates) {
        domain.retain(base, rate.denominator);
        rates.push_back(field.fromFraction(rate));
    }
    std::vector<RationalFunction> observations;
    for (std::size_t i = source.states.size(); i < entries.size(); ++i) {
        const auto observation = readFraction(base, entries[i]);
        domain.retain(base, observation.denominator);
        observations.push_back(field.fromFraction(observation));
    }
    domain.readConditions(base);

    Fractions jets;
    for (auto observation : observations) {
        for (std::size_t order = 0; order < orders; ++order) {
            auto fraction = field.toFraction(observation);
            differential_elimination::checkJetBudget(fraction.numerator);
            differential_elimination::checkJetBudget(fraction.denominator);
            domain.retain(base, fraction.denominator);
            jets.push_back(std::move(fraction));
            if (order + 1 == orders) continue;
            RationalFunction next;
            for (std::size_t i = 0; i < rates.size(); ++i) {
                if (rates[i] == RationalFunction{}) continue;
                next = field.add(next, field.multiply(metric_geometry::derivative(field, observation, i), rates[i]));
            }
            observation = std::move(next);
        }
    }

    const bool localize = domain.excluded != base.constant(1);
    const std::size_t offset = localize ? 1 : 0;
    auto coordinates = source.coordinates;
    coordinates.insert(coordinates.end(), outputs.begin(), outputs.end());
    if (std::set<std::string>(coordinates.begin(), coordinates.end()).size() != coordinates.size() ||
        coordinates.size() + offset > maxVariables)
        throw Error(1, "Use distinct output jets and at most eight total variables including any localization variable.");
    if (localize) {
        std::string auxiliary = "trajectory_localizer";
        while (std::find(coordinates.begin(), coordinates.end(), auxiliary) != coordinates.end()) auxiliary += '_';
        coordinates.insert(coordinates.begin(), std::move(auxiliary));
    }
    Ring target(base.context, {{"variables", coordinates}, {"order", "lex"}});
    const auto targetPolynomial = [&](const Polynomial& polynomial) {
        return differential_elimination::liftPolynomial(target, polynomial, offset, source.coordinates.size());
    };
    Polynomials generators;
    for (const auto& constraint : known.invariants) appendDistinct(generators, targetPolynomial(constraint));
    for (const auto& condition : known.initialEquations) appendDistinct(generators, targetPolynomial(condition));
    for (std::size_t i = 0; i < jets.size(); ++i) {
        auto equation = target.zero();
        Monomial output{};
        output[offset + source.coordinates.size() + i] = 1;
        target.addScaled(equation, targetPolynomial(jets[i].denominator), output, 1);
        target.addScaled(equation, targetPolynomial(jets[i].numerator), {}, -1);
        appendDistinct(generators, std::move(equation));
    }
    if (localize) appendDistinct(generators, restrictNonzero(target, targetPolynomial(domain.excluded)));
    const auto basis = groebner(target, generators).generators;
    Polynomials relations;
    for (const auto& polynomial : basis)
        if (!usesPrefix(polynomial, source.states.size() + offset)) relations.push_back(polynomial);
    const bool empty = isUnitIdeal(target, basis);
    auto report = result(target, relations, "algebraic_certificate_verified", "finite_input_constrained_jet_projection");
    report["conditions"] = Json::array();
    report.update({{"representation", "verified_input_constrained_elimination"}, {"closure", false},
        {"outcome", empty ? "empty_admissible_domain" : "elimination_ideal_verified"},
        {"derivative_order", orders - 1}, {"input_count", source.inputs.size()},
        {"input_invariants", known.invariants.size()}, {"localization_guard", base.source(domain.excluded)},
        {"input_convention", request.contains("input_initial") || request.contains("time_initial")
            ? "specified_initial_snapshot" : "all_admissible_input_and_clock_values"},
        {"scope", "Exact state elimination from finite output-jet equations under a known input differential law. The value gives algebraic projection relations. Source strict signs are relaxed to nonzero conditions."}});
    describeInputLaw(base, known, report);
    return report;
}

Json eliminate(ScalarContext& context, const Json& request) {
    const SourceLayout source(request);
    Ring base(context, {{"variables", source.coordinates}, {"order", "lex"}});
    return eliminate(base, source, request);
}

} // namespace trajectory_identifiability
