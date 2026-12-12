namespace differential_jet_ring {

constexpr std::size_t maxProlongedGenerators = 32;
constexpr std::size_t maxRankTests = 32;

bool exactMonicInsert(Ring& ring, std::vector<Polynomial>& target, const Polynomial& p,
                      std::size_t limit = maxProlongedGenerators) {
    if (p.empty()) return false;
    auto normalized = ring.monic(p);
    if (std::find(target.begin(), target.end(), normalized) != target.end()) return false;
    if (target.size() == limit) throw Error(7, "The differential jet operation exceeded its polynomial limit.");
    target.push_back(std::move(normalized));
    return true;
}

class Layout {
public:
    Layout(const Json& request, bool dae)
        : jets(request.at("variables").get<std::vector<std::string>>()),
          parameters(request.value("parameters", std::vector<std::string>{})),
          time(request.value("time", std::string{})),
          columns(request.at("jet_columns").get<std::size_t>()),
          keepOrder(request.value("keep_order", std::size_t{})),
          ranking(request.value("ranking", std::string("orderly"))) {
        if (columns == 0 || columns > maxVariables || jets.empty() || jets.size() % columns != 0 ||
            keepOrder >= columns || (dae && columns < 2) ||
            jets.size() + parameters.size() + !time.empty() > maxVariables)
            throw Error(1, "Use one row per state, at most eight distinct jet, clock and parameter symbols, and a retained order present in the layout.");
        states = jets.size() / columns;
        weights=request.value("ranking_weights",std::vector<int>{});
        if (ranking=="weighted_orderly") {
            if(weights.size()!=states||std::ranges::any_of(weights,[](int w){return w < -64 || w > 64;}))
                throw Error(1,"A weighted orderly ranking needs one integer weight in -64..64 per state.");
        } else if ((ranking!="orderly"&&ranking!="elimination")||!weights.empty())
            throw Error(1,"Use orderly, elimination, or weighted_orderly with state weights.");
    }

    std::vector<std::string> ranked(bool projection = false) const {
        std::vector<std::string> order;
        const auto append = [&](std::size_t state, std::size_t derivative) {
            order.push_back(jets.at(state * columns + derivative));
        };
        if (projection || ranking == "orderly") {
            for (std::size_t derivative = columns; derivative-- > 0;)
                for (std::size_t state = 0; state < states; ++state) append(state, derivative);
        } else if(ranking=="weighted_orderly") {
            std::vector<std::pair<std::size_t,std::size_t>> indexes;
            for(std::size_t state=0;state<states;++state)
                for(std::size_t derivative=columns;derivative-- > 0;)
                    indexes.emplace_back(state,derivative);
            const auto weight=[&](const auto& index){return weights[index.first]+static_cast<int>(index.second);};
            std::stable_sort(indexes.begin(),indexes.end(),[&](const auto& a,const auto& b){return weight(a)>weight(b);});
            for(const auto& [state,derivative]:indexes)append(state,derivative);
        } else {
            for (std::size_t state = 0; state < states; ++state)
                for (std::size_t derivative = columns; derivative-- > 0;) append(state, derivative);
        }
        if (!time.empty()) order.push_back(time);
        order.insert(order.end(), parameters.begin(), parameters.end());
        return order;
    }

    std::size_t eliminated() const { return states * (columns - 1 - keepOrder); }

    std::vector<std::string> jets;
    std::vector<std::string> parameters;
    std::string time;
    std::size_t columns;
    std::size_t keepOrder;
    std::string ranking;
    std::vector<int> weights;
    std::size_t states{};
};

class JetDerivation {
public:
    JetDerivation(const Layout& layout, const Ring& ring)
        : columns_(layout.columns), states_(layout.states), clock_(ring.ids.size()) {
        for (const auto& jet : layout.jets) positions_.push_back(position(ring, jet));
        if (!layout.time.empty()) clock_ = position(ring, layout.time);
    }

    std::size_t at(std::size_t state, std::size_t order) const {
        return positions_.at(state * columns_ + order);
    }

    std::size_t order(const Polynomial& input, std::size_t state) const {
        for (std::size_t derivative = columns_; derivative-- > 0;) {
            const auto variable = at(state, derivative);
            if (std::any_of(input.begin(), input.end(), [variable](const auto& term) {
                return term.first[variable] != 0;
            })) return derivative;
        }
        return 0;
    }

    Polynomial differentiate(Ring& ring, const Polynomial& input) const {
        auto out = clock_ < ring.ids.size() ? ring.derivative(input, clock_) : ring.zero();
        for (std::size_t state = 0; state < states_; ++state) {
            for (std::size_t derivative = 0; derivative < columns_; ++derivative) {
                auto partial = ring.derivative(input, at(state, derivative));
                if (partial.empty()) continue;
                if (derivative + 1 == columns_)
                    throw Error(1, "The next total derivative requires a higher jet than the layout declares.");
                Monomial next{};
                next[at(state, derivative + 1)] = 1;
                ring.addScaled(out, partial, next, 1);
            }
        }
        return out;
    }

    std::vector<Polynomial> prolong(Ring& ring, const std::vector<Polynomial>& input) const {
        std::vector<Polynomial> out;
        for (const auto& equation : input) {
            exactMonicInsert(ring, out, equation);
            std::size_t highest{};
            for (std::size_t state = 0; state < states_; ++state)
                highest = std::max(highest, order(equation, state));
            auto derivative = equation;
            for (std::size_t next = highest + 1; next < columns_; ++next) {
                derivative = differentiate(ring, derivative);
                if (derivative.empty()) break;
                exactMonicInsert(ring, out, derivative);
            }
        }
        return out;
    }

private:
    static std::size_t position(const Ring& ring, const std::string& id) {
        const auto at = std::find(ring.ids.begin(), ring.ids.end(), id);
        if (at == ring.ids.end()) throw Error(4, "Unknown internal differential jet index.");
        return static_cast<std::size_t>(at - ring.ids.begin());
    }

    std::size_t columns_;
    std::size_t states_;
    std::size_t clock_;
    std::vector<std::size_t> positions_;
};

void requireUnconditional(ScalarContext& context) {
    if (context.complex() || context.approximate() || !context.conditions().empty())
        throw Error(1, "Use exact, unconditional polynomial expressions over Q.");
}

Json normalForm(ScalarContext& context, const Json& request) {
    const Layout layout(request, false);
    Ring ring(context, {{"variables", layout.ranked()}});
    const JetDerivation derivation(layout, ring);
    const auto generators = ring.polynomials(request.at("entries"));
    const auto queries = ring.polynomials(request.at("queries"));
    if (generators.empty() || queries.empty()) throw Error(1, "Supply nonempty generator and query columns.");
    requireUnconditional(context);
    const auto prolonged = derivation.prolong(ring, generators);
    const auto basis = groebner(ring, prolonged);
    std::vector<Polynomial> remainders;
    Json reductions = Json::array();
    for (const auto& query : queries) {
        auto division = ring.divide(query, basis.generators);
        verifyCombination(ring, query, division.remainder, basis.generators, division.quotients);
        reductions.push_back(ring.sources(division.quotients));
        remainders.push_back(std::move(division.remainder));
    }
    auto out = result(ring, remainders, "algebraic_certificate_verified", "complete_for_finite_jet_ideal");
    out["ranking"] = layout.ranking;
    out["ranking_weights"] = layout.weights;
    out["jet_order"] = layout.columns - 1;
    out["prolonged_generators"] = ring.sources(prolonged);
    out["prolonged_count"] = prolonged.size();
    out["basis"] = ring.sources(basis.generators);
    out["basis_certificates"] = Json::array();
    for (const auto& row : basis.certificates) out["basis_certificates"].push_back(ring.sources(row));
    out["query_certificates"] = std::move(reductions);
    out["verification_scope"] =
        "The ideal is generated by the declared rational polynomial equations and their prolongations through the declared jet order. A nonzero remainder does not exclude membership at a higher order.";
    return out;
}

using IndexList = std::vector<std::size_t>;

void indexCombinations(std::size_t size, std::size_t count, IndexList& prefix,
                       std::vector<IndexList>& output, std::size_t next = 0) {
    if (count == 0) {
        output.push_back(prefix);
        return;
    }
    for (std::size_t i = next; i + count <= size; ++i) {
        prefix.push_back(i);
        indexCombinations(size, count - 1, prefix, output, i + 1);
        prefix.pop_back();
    }
}

Polynomial minorDeterminant(Ring& ring, const std::vector<std::vector<Polynomial>>& matrix,
                            const IndexList& rows, const IndexList& columns) {
    auto out = ring.zero();
    auto permutation = columns;
    do {
        auto term = ring.constant(1);
        int sign = 1;
        for (std::size_t i = 0; i < rows.size(); ++i) {
            term = ring.multiply(term, matrix.at(rows[i]).at(permutation[i]));
            for (std::size_t j = 0; j < i; ++j)
                if (permutation[j] > permutation[i]) sign = -sign;
        }
        ring.addScaled(out, term, {}, sign);
    } while (std::next_permutation(permutation.begin(), permutation.end()));
    return out;
}

std::vector<std::vector<Polynomial>> rankMarkers(Ring& ring, const JetDerivation& derivation,
                                                const Layout& layout,
                                                const std::vector<Polynomial>& equations) {
    IndexList leaders(layout.states, 1);
    for (std::size_t state = 0; state < layout.states; ++state)
        for (const auto& equation : equations)
            leaders[state] = std::max(leaders[state], derivation.order(equation, state));

    std::vector<std::vector<Polynomial>> jacobian;
    for (const auto& equation : equations) {
        std::vector<Polynomial> row;
        for (std::size_t state = 0; state < layout.states; ++state)
            row.push_back(ring.derivative(equation, derivation.at(state, leaders[state])));
        if (std::any_of(row.begin(), row.end(), [](const auto& e) { return !e.empty(); }))
            jacobian.push_back(std::move(row));
    }
    const auto maxRank = std::min(jacobian.size(), layout.states);
    std::vector<std::vector<Polynomial>> out(maxRank + 1);
    std::size_t tests{};
    for (std::size_t order = 1; order <= maxRank; ++order) {
        std::vector<IndexList> rows, columns;
        IndexList prefix;
        indexCombinations(jacobian.size(), order, prefix, rows);
        indexCombinations(layout.states, order, prefix, columns);
        for (const auto& r : rows) for (const auto& c : columns) {
            if (++tests > maxRankTests) throw Error(7, "The highest-jet Jacobian exceeds 32 minor tests.");
            exactMonicInsert(ring, out[order], minorDeterminant(ring, jacobian, r, c));
        }
    }
    return out;
}

std::vector<Polynomial> copyPolynomials(Ring& from, Ring& to, const std::vector<Polynomial>& values) {
    std::vector<Polynomial> out;
    for (const auto& value : values) out.push_back(to.polynomial(from.source(value)));
    return out;
}

Json daeDecompose(ScalarContext& context, const Json& request) {
    const Layout layout(request, true);
    Ring ring(context, {{"variables", layout.ranked(true)}});
    const JetDerivation derivation(layout, ring);
    const auto equations = ring.polynomials(request.at("entries"));
    if (equations.empty()) throw Error(1, "Supply a nonempty implicit polynomial equation column.");
    requireUnconditional(context);
    const auto prolonged = derivation.prolong(ring, equations);
    const auto minors = rankMarkers(ring, derivation, layout, equations);
    const bool persistent = request.value("persistent_rank", false);
    auto out = groebnerReport(ring, groebner(ring, prolonged), layout.eliminated());
    Json strata = Json::array();
    Json omitted = Json::array();
    std::size_t unsaturated{};
    std::vector<Polynomial> higherMinors;

    const auto branch = [&](std::size_t rank, const Polynomial& guard, const std::vector<Polynomial>& zeroMinors,
                            const std::vector<Polynomial>& rankZeroMinors) {
        auto branchGenerators = prolonged;
        for (const auto& equation : zeroMinors) exactMonicInsert(ring, branchGenerators, equation);
        if (persistent)
            for (const auto& equation : derivation.prolong(ring, rankZeroMinors))
                exactMonicInsert(ring, branchGenerators, equation);

        const bool useAuxiliary = !constantPolynomial(guard) && ring.ids.size() < maxVariables;
        auto variables = ring.ids;
        std::string auxiliary = "penta_jet_saturation_auxiliary";
        while (std::find(variables.begin(), variables.end(), auxiliary) != variables.end()) auxiliary += "_";
        if (useAuxiliary) variables.insert(variables.begin(), auxiliary);
        Ring branchRing(context, {{"variables", variables}});
        auto branchIdeal = useAuxiliary ? copyPolynomials(ring, branchRing, branchGenerators) : branchGenerators;
        if (useAuxiliary) {
            auto inverseEquation = branchRing.polynomial(auxiliary + "*(" + ring.source(guard) + ")-1");
            branchIdeal.push_back(std::move(inverseEquation));
        }
        auto basis = groebner(branchRing, branchIdeal);
        const auto unit = std::find_if(basis.generators.begin(), basis.generators.end(), constantPolynomial);
        if (unit != basis.generators.end()) {
            const auto index = static_cast<std::size_t>(unit - basis.generators.begin());
            omitted.push_back({{"rank", rank}, {"zero_minors", ring.sources(zeroMinors)},
                {"nonzero_minor", ring.source(guard)}, {"contradiction", branchRing.source(*unit)},
                {"certificate_generators", branchRing.sources(branchIdeal)},
                {"certificate", branchRing.sources(basis.certificates.at(index))}});
            return;
        }

        const bool openProjection = useAuxiliary || constantPolynomial(guard);
        if (!openProjection) {
            auto reduced = ring.divide(guard, basis.generators);
            verifyCombination(ring, guard, reduced.remainder, basis.generators, reduced.quotients);
            if (reduced.remainder.empty()) {
                omitted.push_back({{"rank", rank}, {"zero_minors", ring.sources(zeroMinors)},
                    {"nonzero_minor", ring.source(guard)}, {"contradiction", ring.source(guard)},
                    {"certificate_generators", ring.sources(basis.generators)},
                    {"certificate", ring.sources(reduced.quotients)}});
                return;
            }
            ++unsaturated;
        }
        auto projection = groebnerReport(branchRing, std::move(basis), layout.eliminated() + useAuxiliary);
        strata.push_back({
            {"rank", rank}, {"zero_minors", ring.sources(zeroMinors)}, {"nonzero_minor", ring.source(guard)},
            {"finite_jet_generators", ring.sources(branchGenerators)},
            {"projection", projection.at("entries")}, {"projection_certificates", projection.at("membership_certificates")},
            {"certificate_generators", branchRing.sources(branchIdeal)},
            {"projection_kind", openProjection ? "elimination_ideal_on_rank_stratum" : "necessary_equations_before_saturation"}
        });
    };

    for (std::size_t rank = minors.size() - 1; rank > 0; --rank) {
        auto zeroMinors = higherMinors;
        for (const auto& marker : minors[rank]) {
            branch(rank, marker, zeroMinors, higherMinors);
            exactMonicInsert(ring, zeroMinors, marker);
        }
        higherMinors = std::move(zeroMinors);
    }
    branch(0, ring.constant(1), higherMinors, higherMinors);
    out["jet_order"] = layout.columns - 1;
    out["keep_order"] = layout.keepOrder;
    out["prolonged_generators"] = ring.sources(prolonged);
    out["prolonged_count"] = prolonged.size();
    out["component_count"] = strata.size();
    out["excluded_component_count"] = omitted.size();
    out["excluded_components"] = std::move(omitted);
    out["unsaturated_count"] = unsaturated;
    out["persistent_rank"] = persistent ? 1 : 0;
    out["components"] = std::move(strata);
    out["coverage"] = "complete_for_rank_partition_of_declared_finite_jet_system";
    out["verification_scope"] = persistent
        ? "Higher-rank minors are prolonged on intervals of constant rank. The first nonzero minor only partitions points at the current order. Projected ideals give algebraic closure information, without asserting actual real lifts, analytic solutions or the differentiation index."
        : "Highest-jet minors partition the prolonged algebraic jet system pointwise. Each projected ideal gives algebraic closure information; actual real lifts, analytic solutions and the differentiation index are not asserted.";
    return out;
}

Json discover(ScalarContext& context, const Json& request) {
    auto states = request.at("variables").get<std::vector<std::string>>();
    const auto parameters = request.value("parameters", std::vector<std::string>{});
    const auto clock = request.value("time", std::string{});
    auto variables = states;
    variables.insert(variables.end(), parameters.begin(), parameters.end());
    if (!clock.empty()) variables.push_back(clock);
    Ring ring(context, {{"variables", variables}});
    auto field = ring.polynomials(request.at("entries"));
    if (field.size() != states.size() || states.empty())
        throw Error(1, "Invariant discovery needs one polynomial field component per state.");
    auto supplied = ring.polynomials(request.value("candidates", Json::array()));
    requireUnconditional(context);
    field.resize(variables.size(), ring.zero());
    if (!clock.empty()) field.back() = ring.constant(1);

    std::vector<Polynomial> candidates;
    std::vector<Polynomial> directions;
    const auto addCandidate = [&](const Polynomial& value) {
        if (!constantPolynomial(value)) exactMonicInsert(ring, candidates, value, 96);
    };
    for (std::size_t i = 0; i < states.size(); ++i) {
        addCandidate(ring.polynomial(states.at(i)));
        directions.push_back(field[i]);
    }
    for (std::size_t i = 1; i < states.size(); ++i)
        for (std::size_t j = 0; j < i; ++j) {
            auto difference = field[i];
            ring.addScaled(difference, field[j], {}, -1);
            directions.push_back(std::move(difference));
            auto sum = field[i];
            ring.addScaled(sum, field[j], {}, 1);
            directions.push_back(std::move(sum));
        }
    directions.insert(directions.end(), supplied.begin(), supplied.end());
    std::size_t factored{};
    for (const auto& direction : directions) {
        if (constantPolynomial(direction)) continue;
        addCandidate(direction);
#ifdef PENTA_HAVE_FLINT
        // Keep exact checking available when optional factorization is outside its resource bounds.
        if (variables.size() > 4 || direction.size() > 256) continue;
        try {
            const auto factors = polynomialFactorization(ring, direction, false, {});
            for (const auto& factor : factors.at("entries")) addCandidate(ring.polynomial(factor));
            ++factored;
        } catch (const Error& error) {
            if (error.status != 7) throw;
        }
#endif
    }
    if (variables.size() <= 4)
        for (const auto& firstIntegral : darbouxFamily(ring, field, ring.zero(), 2))
            addCandidate(firstIntegral);

    Json branches = Json::array();
    std::vector<Polynomial> invariant;
    std::vector<Polynomial> cofactors;
    for (const auto& candidate : candidates) {
        const auto derivative = lieDerivative(ring, candidate, field);
        const auto division = ring.divide(derivative, {candidate});
        if (!division.remainder.empty()) continue;
        verifyCombination(ring, derivative, division.remainder, {candidate}, division.quotients);
        branches.push_back({{"kind", "invariant_hypersurface"}, {"equations", ring.sources({candidate})},
                            {"derivative_certificates", Json::array({ring.sources(division.quotients)})}});
        invariant.push_back(candidate);
        cofactors.push_back(division.quotients.front());
    }

    if (clock.empty()) {
        std::vector<Polynomial> equilibrium;
        for (std::size_t i = 0; i < states.size(); ++i) exactMonicInsert(ring, equilibrium, field[i]);
        const auto basis = groebner(ring, equilibrium);
        if (!equilibrium.empty() &&
            std::none_of(basis.generators.begin(), basis.generators.end(), constantPolynomial)) {
            Json certificates = Json::array();
            for (const auto& candidate : equilibrium) {
                const auto derivative = lieDerivative(ring, candidate, field);
                const auto division = ring.divide(derivative, basis.generators);
                verifyCombination(ring, derivative, division.remainder, basis.generators, division.quotients);
                if (!division.remainder.empty()) throw Error(4, "Inconsistent equilibrium ideal certificate.");
                certificates.push_back(ring.sources(division.quotients));
            }
            branches.push_back({{"kind", "equilibrium_ideal"}, {"equations", ring.sources(equilibrium)},
                                {"certificate_basis", ring.sources(basis.generators)},
                                {"derivative_certificates", std::move(certificates)}});
        }
    }

    auto out = result(ring, invariant, "algebraic_certificate_verified", "bounded_invariant_candidate_search");
    out["cofactors"] = ring.sources(cofactors);
    out["components"] = std::move(branches);
    out["component_count"] = out["components"].size();
    out["candidate_count"] = candidates.size();
    out["factored_seed_count"] = factored;
    out["verification_scope"] =
        "Each reported hypersurface has an exact Darboux identity. Candidates are coordinates, field components, pairwise sums/differences, bounded native factors, degree-two polynomial first integrals (up to four symbols) and optional seeds. The equilibrium ideal is checked in autonomous fields. Real nonemptiness, irreducibility of whole seeds and enumeration of all invariant sets are not asserted.";
    return out;
}

} // namespace differential_jet_ring
