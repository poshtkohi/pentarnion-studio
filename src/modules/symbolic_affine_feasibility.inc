// Included by the predicate feasibility implementation after the common sign evaluator.

using AffineCoefficients = std::array<Rational, maxVariables + 1>;
using AffinePoint = std::array<Rational, maxVariables>;

constexpr std::size_t maximumAffineForms = 24;
constexpr std::size_t maximumAffineRows = 256;
constexpr std::size_t maximumAffineCells = 512;

bool constantAffine(const AffineCoefficients& value) {
    return std::all_of(value.begin(), value.end() - 1, [](const Rational& entry) { return entry == 0; });
}

Rational affineValue(const AffineCoefficients& value, const AffinePoint& point) {
    Rational result = value.back();
    for (std::size_t i = 0; i < point.size(); ++i) result += value[i] * point[i];
    checkCoefficient(result);
    return result;
}

struct AffineConstraint {
    AffineCoefficients form;
    bool strict;
};

using AffineSystem = std::vector<AffineConstraint>;

bool satisfies(const AffineConstraint& row, const AffinePoint& point) {
    const auto value = affineValue(row.form, point);
    return row.strict ? value > 0 : value >= 0;
}

// Keep the inequality under a positive rescaling, and merge duplicate rows.
bool retainAffineRow(ScalarContext& context, AffineSystem& rows, AffineConstraint row) {
    context.tick(row.form.size());
    const auto slope = std::find_if(row.form.begin(), row.form.end() - 1,
                                   [](const Rational& x) { return x != 0; });
    if (slope == row.form.end() - 1) return row.strict ? row.form.back() > 0 : row.form.back() >= 0;
    const Rational scale = abs(*slope);
    for (auto& entry : row.form) {
        entry /= scale;
        checkCoefficient(entry);
    }
    for (auto& old : rows) {
        context.tick();
        if (old.form != row.form) continue;
        old.strict = old.strict || row.strict;
        return true;
    }
    if (rows.size() >= maximumAffineRows)
        throw Error(7, "Multivariate feasibility exceeds 256 projected affine constraints.");
    rows.push_back(std::move(row));
    return true;
}

std::size_t affineEliminationVariable(ScalarContext& context, const AffineSystem& rows,
                                     const std::vector<std::size_t>& variables) {
    std::size_t best = variables.front();
    std::size_t smallestCost = maximumAffineRows * maximumAffineRows;
    for (const auto variable : variables) {
        context.tick(rows.size() + 1);
        std::size_t lower = 0, upper = 0;
        for (const auto& row : rows) {
            lower += row.form[variable] > 0;
            upper += row.form[variable] < 0;
        }
        const auto cost = lower * upper + (rows.size() - lower - upper);
        if (cost < smallestCost) {
            smallestCost = cost;
            best = variable;
        }
    }
    return best;
}

struct AffineBound {
    Rational value;
    bool strict;
};

Rational liftAffineCoordinate(ScalarContext& context, std::size_t variable, const AffinePoint& point,
                              const std::vector<const AffineConstraint*>& lowerRows,
                              const std::vector<const AffineConstraint*>& upperRows) {
    const auto bound = [&](const auto& rows, bool lower) -> std::optional<AffineBound> {
        std::optional<AffineBound> best;
        for (const auto* row : rows) {
            context.tick(point.size());
            // This coordinate is still zero in the partially lifted point.
            const Rational value = -affineValue(row->form, point) / row->form[variable];
            checkCoefficient(value);
            if (!best || (lower ? value > best->value : value < best->value)) {
                best = AffineBound{value, row->strict};
            } else if (value == best->value) {
                best->strict = best->strict || row->strict;
            }
        }
        return best;
    };

    const auto lower = bound(lowerRows, true);
    const auto upper = bound(upperRows, false);
    if (lower && upper) return Rational((lower->value + upper->value) / 2);
    if (lower) return Rational(lower->value + (lower->strict ? 1 : 0));
    if (upper) return Rational(upper->value - (upper->strict ? 1 : 0));
    return 0;
}

// Fourier–Motzkin projection is exact for real affine inequalities. A paired
// bound is strict if either contributing bound is strict.
bool projectAffine(ScalarContext& context, const AffineSystem& rows, std::vector<std::size_t> variables,
                   AffinePoint& point) {
    if (rows.empty()) return true;
    if (variables.empty()) throw Error(4, "Affine feasibility left an unprojected constraint.");
    const auto variable = affineEliminationVariable(context, rows, variables);
    variables.erase(std::find(variables.begin(), variables.end(), variable));

    std::vector<const AffineConstraint*> lower, upper;
    AffineSystem projected;
    for (const auto& row : rows) {
        const auto& slope = row.form[variable];
        if (slope > 0) lower.push_back(&row);
        else if (slope < 0) upper.push_back(&row);
        else if (!retainAffineRow(context, projected, row)) return false;
    }
    for (const auto* a : lower) {
        for (const auto* b : upper) {
            context.tick(a->form.size());
            AffineConstraint combined{{}, a->strict || b->strict};
            const auto& positive = a->form[variable];
            const auto& negative = b->form[variable];
            for (std::size_t i = 0; i < combined.form.size(); ++i) {
                if (i == variable) continue;
                combined.form[i] = positive * b->form[i] - negative * a->form[i];
                checkCoefficient(combined.form[i]);
            }
            if (!retainAffineRow(context, projected, std::move(combined))) return false;
        }
    }
    if (!projectAffine(context, projected, std::move(variables), point)) return false;
    point[variable] = liftAffineCoordinate(context, variable, point, lower, upper);
    checkCoefficient(point[variable]);
    return true;
}

class AffineSignTable {
public:
    explicit AffineSignTable(Ring& ring) : ring_(ring), variables_(ring.ids.size()) {
        std::iota(variables_.begin(), variables_.end(), std::size_t{0});
    }

    Atom compile(const SourceAtom& source) {
        return compileAtom(ring_, source, [&](Ring::Fraction fraction) {
            const auto [numerator, numeratorSign] = insert(fraction.numerator);
            const auto [denominator, denominatorSign] = insert(fraction.denominator);
            return FractionSign{numerator, denominator, numeratorSign * denominatorSign};
        });
    }

    template<class Visitor>
    void visitCells(Visitor&& visit) {
        std::vector<std::size_t> varying;
        std::vector<int> signs(forms_.size());
        for (std::size_t i = 0; i < forms_.size(); ++i) {
            if (constantAffine(forms_[i])) signs[i] = signOf(forms_[i].back());
            else varying.push_back(i);
        }
        if (varying.size() > maximumAffineForms)
            throw Error(7, "Multivariate feasibility supports up to 24 distinct affine comparison forms.");

        AffineSystem active;
        std::size_t cells = 0;
        const auto traverse = [&](const auto& self, std::size_t depth, const AffinePoint& sample) -> void {
            ring_.context.tick(forms_.size() + 1);
            if (depth == varying.size()) {
                if (++cells > maximumAffineCells)
                    throw Error(7, "Multivariate feasibility exceeds 512 nonempty affine sign cells.");
                // Each stored sign and the rational witness are verified on the original forms.
                for (std::size_t i = 0; i < forms_.size(); ++i)
                    if (signOf(affineValue(forms_[i], sample)) != signs[i])
                        throw Error(4, "An affine sign cell failed exact witness verification.");
                visit(signs, sample);
                return;
            }
            const auto index = varying[depth];
            const auto& form = forms_[index];
            auto negative = form;
            for (auto& value : negative) value = -value;
            const int sampleSign = signOf(affineValue(form, sample));
            for (const int desired : {-1, 0, 1}) {
                signs[index] = desired;
                const auto parentSize = active.size();
                if (desired >= 0) active.push_back({form, desired > 0});
                if (desired <= 0) active.push_back({negative, desired < 0});
                if (desired == sampleSign) {
                    self(self, depth + 1, sample);
                } else {
                    AffinePoint candidate{};
                    if (projectAffine(ring_.context, active, variables_, candidate)) {
                        for (const auto& row : active) {
                            ring_.context.tick(candidate.size());
                            if (!satisfies(row, candidate))
                                throw Error(4, "Affine feasibility witness violates its projected conditions.");
                        }
                        self(self, depth + 1, candidate);
                    }
                }
                active.resize(parentSize);
            }
        };
        traverse(traverse, 0, AffinePoint{});
    }

    Json definingForms() {
        Json output = Json::array();
        for (const auto& coefficients : forms_) {
            auto polynomial = ring_.constant(coefficients.back());
            for (std::size_t i = 0; i < variables_.size(); ++i) {
                Monomial term{};
                term[i] = 1;
                ring_.addTerm(polynomial, term, coefficients[i]);
            }
            output.push_back(ring_.source(polynomial));
        }
        return output;
    }

private:
    std::pair<std::size_t, int> insert(const Polynomial& polynomial) {
        AffineCoefficients form{};
        for (const auto& [term, coefficient] : polynomial) {
            ring_.context.tick();
            const auto power = degree(term);
            if (power > 1)
                throw Error(1, "With multiple unbound symbols, feasibility requires affine rational numerators, denominators and guards.");
            if (power == 0) form.back() = coefficient;
            else {
                const auto it = std::find(term.begin(), term.end(), std::uint8_t{1});
                form[static_cast<std::size_t>(it - term.begin())] = coefficient;
            }
        }
        const auto first = std::find_if(form.begin(), form.end(), [](const Rational& x) { return x != 0; });
        const Rational scale = first == form.end() ? Rational(1) : *first;
        for (auto& coefficient : form) {
            coefficient /= scale;
            checkCoefficient(coefficient);
        }
        const auto existing = std::find(forms_.begin(), forms_.end(), form);
        if (existing != forms_.end()) return {static_cast<std::size_t>(existing - forms_.begin()), signOf(scale)};
        forms_.push_back(std::move(form));
        return {forms_.size() - 1, signOf(scale)};
    }

    Ring& ring_;
    std::vector<std::size_t> variables_;
    std::vector<AffineCoefficients> forms_;
};

Json assessAffine(ScalarContext& context, const Json& predicateTree, const std::vector<SourceAtom>& sources,
                  const std::set<std::string>& names) {
    if (names.size() > maxVariables) return unknown("Affine feasibility supports up to eight unbound real symbols.");
    const std::vector<std::string> ids(names.begin(), names.end());
    Ring ring(context, {{"variables", ids}});
    AffineSignTable table(ring);
    std::vector<Atom> atoms;
    atoms.reserve(sources.size());
    for (const auto& source : sources) atoms.push_back(table.compile(source));

    Json report = {{"execution", "completed"}, {"coverage", "complete_multivariate_affine_real"},
                   {"evidence", "exact_affine_sign_partition"}, {"diagnostic", ""},
                   {"variable", ""}, {"variables", ids}, {"polynomial", ""}, {"forms", table.definingForms()},
                   {"witness", Json::object()}, {"cells", Json::array()}};
    std::size_t satisfying = 0, undefined = 0, unresolved = 0;
    table.visitCells([&](const std::vector<int>& signs, const AffinePoint& point) {
        std::size_t index = 0;
        const auto truth = evaluateTree(context, predicateTree, atoms, signs, index);
        report["cells"].push_back({{"signs", signs}, {"truth", cellTruthLabel(truth)}});
        if (truth == CellTruth::True && satisfying++ == 0) {
            Json assignment = Json::object();
            for (std::size_t i = 0; i < ids.size(); ++i) assignment[ids[i]] = point[i].str();
            report["witness"] = {{"kind", "rational_tuple"}, {"assignment", std::move(assignment)}, {"signs", signs}};
        }
        if (truth == CellTruth::Undefined) ++undefined;
        if (truth == CellTruth::Unproved) ++unresolved;
    });
    completeReport(report, satisfying, undefined, unresolved, "partial_multivariate_affine_real");
    return report;
}
