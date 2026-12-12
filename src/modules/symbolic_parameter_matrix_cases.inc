// Included after the Sturm helpers and exact rational function field.
// Determinantal guards partition the real parameter domain by the first nonzero
// minor in descending order, and Cramer's rule provides branch certificates.

using ParameterTable = std::vector<std::vector<Polynomial>>;
using MatrixIndices = std::vector<std::size_t>;

struct ParameterPivot {
    MatrixIndices rows, cols;
    Polynomial determinant;
};

std::vector<MatrixIndices> matrixSubsets(std::size_t count, std::size_t size) {
    std::vector<MatrixIndices> subsets;
    MatrixIndices indices;
    const auto visit = [&](const auto& recurse, std::size_t start) -> void {
        if (indices.size() == size) {
            subsets.push_back(indices);
            return;
        }
        const auto left = size - indices.size();
        for (std::size_t i = start; i + left <= count; ++i) {
            indices.push_back(i);
            recurse(recurse, i + 1);
            indices.pop_back();
        }
    };
    visit(visit, 0);
    return subsets;
}

Polynomial parameterMinor(Ring& ring, const ParameterTable& matrix,
                          std::span<const std::size_t> rows, std::span<const std::size_t> cols) {
    ring.context.tick();
    if (rows.empty()) return ring.constant(1);
    if (rows.size() == 1) return matrix[rows.front()][cols.front()];
    auto determinant = ring.zero();
    for (std::size_t j = 0; j < cols.size(); ++j) {
        const auto& entry = matrix[rows.front()][cols[j]];
        if (entry.empty()) continue;
        MatrixIndices remaining(cols.begin(), cols.end());
        remaining.erase(remaining.begin() + static_cast<std::ptrdiff_t>(j));
        const auto term = ring.multiply(entry, parameterMinor(ring, matrix, rows.subspan(1), remaining));
        ring.addScaled(determinant, term, {}, j % 2 ? -1 : 1);
    }
    return determinant;
}

std::vector<ParameterPivot> parameterPivots(Ring& ring, const ParameterTable& matrix,
                                            std::size_t columns, std::size_t rank) {
    const auto matchingRows = matrixSubsets(matrix.size(), rank);
    const auto matchingColumns = matrixSubsets(columns, rank);
    std::vector<ParameterPivot> candidates;
    for (const auto& rows : matchingRows) {
        for (const auto& cols : matchingColumns) {
            auto minor = parameterMinor(ring, matrix, rows, cols);
            if (minor.empty()) continue;
            if (constantPolynomial(minor)) {
                // A constant witness is preferable to conditional pivots at this
                // rank and guarantees that no lower rank is possible.
                return {{rows, cols, std::move(minor)}};
            }
            candidates.push_back({rows, cols, std::move(minor)});
        }
    }
    return candidates;
}

struct ParameterGuard {
    std::string relation;
    Polynomial polynomial;
};
using ParameterGuards = std::vector<ParameterGuard>;

bool matrixGuardHolds(std::string_view relation, const Rational& value) {
    if (relation == "nonnegative") return value >= 0;
    if (relation == "branch") return value > 0;
    return checkCaseRelation(relation, value);
}

bool parameterRootExists(Ring& ring, const ParameterGuards& guards) {
    // Only called for one parameter with equality and nonzero conditions.
    auto common = ring.zero();
    for (const auto& guard : guards) {
        if (guard.relation != "zero") continue;
        if (guard.polynomial.empty()) continue;
        common = common.empty() ? ring.monic(guard.polynomial) : ring.gcd(common, guard.polynomial);
    }
    if (common.empty()) {
        return std::none_of(guards.begin(), guards.end(), [](const auto& guard) {
            return guard.relation == "nonzero" && guard.polynomial.empty();
        });
    }
    if (constantPolynomial(common)) return false;
    common = ring.exactQuotient(common, ring.gcd(common, ring.derivative(common, 0)));
    for (const auto& guard : guards) {
        if (guard.relation != "nonzero") continue;
        common = ring.exactQuotient(common, ring.gcd(common, guard.polynomial));
        if (constantPolynomial(common)) return false;
    }
    const auto sequence = sturmSequence(ring, common);
    const auto infinity = [&](bool negative) {
        std::size_t signChanges = 0;
        int previous = 0;
        for (const auto& polynomial : sequence) {
            ring.context.tick();
            const auto& [monomial, coefficient] = *polynomial.rbegin();
            const bool flip = negative && degree(monomial) % 2;
            const int sign = ((coefficient > 0) != flip) ? 1 : -1;
            if (previous && previous != sign) ++signChanges;
            previous = sign;
        }
        return signChanges;
    };
    return infinity(true) > infinity(false);
}

struct ParameterFeasibility {
    std::string_view status;
    std::vector<std::string> witness;
    std::string evidence{};
    Json graphProof=nullptr;
};

ParameterFeasibility parameterFeasibility(Ring& ring, const ParameterGuards& guards,
                                          const ParameterGuards& inherited) {
    ParameterGuards all = inherited;
    all.insert(all.end(), guards.begin(), guards.end());
    const bool univariateExact = ring.ids.size() == 1 &&
        std::all_of(all.begin(), all.end(), [](const auto& guard) {
            return guard.relation == "zero" || guard.relation == "nonzero";
        });
    if (univariateExact)
        return {parameterRootExists(ring, all) ? "proved_nonempty" : "proved_empty", {}};

    // A bounded set of rational probes can certify nonemptiness. Failure to
    // find a witness leaves the branch unresolved.
    std::vector<Rational> point(ring.ids.size());
    const auto holds = [&] {
        return std::all_of(all.begin(), all.end(), [&](const auto& guard) {
            return matrixGuardHolds(guard.relation, exactAt(ring, guard.polynomial, point));
        });
    };
    for (const int level : {0, 1, -1, 2, -2}) {
        std::fill(point.begin(), point.end(), level);
        if (holds()) return {"proved_nonempty", std::vector<std::string>(point.size(), std::to_string(level))};
    }
    std::fill(point.begin(), point.end(), 0);
    for (std::size_t i = 0; i < point.size(); ++i) {
        for (const int level : {1, -1, 2, -2}) {
            point[i] = level;
            if (!holds()) continue;
            auto witness = std::vector<std::string>(point.size(), "0");
            witness[i] = std::to_string(level);
            return {"proved_nonempty", std::move(witness)};
        }
        point[i] = 0;
    }
    return {"unresolved", {}};
}

// Affine equalities define a rational affine subspace. Reducing by its
// exact equations lets us prove contradictions with nonzero guards even
// when those guards are nonlinear. Unresolved nonlinear equalities remain
// in the reported determinantal locus.
ParameterFeasibility multivariateRationalFeasibility(Ring& ring, const ParameterGuards& guards,
                                                    const ParameterGuards& inherited) {
    std::vector<Polynomial> equalities;
    for (const auto& guard : guards)
        if (guard.relation == "zero" && !guard.polynomial.empty())
            equalities.push_back(guard.polynomial);

    std::vector<Polynomial> affineBasis;
    const auto reduce = [&](const Polynomial& input) {
        return affineBasis.empty() ? input : ring.divide(input, affineBasis).remainder;
    };
    const auto empty = [] {
        return ParameterFeasibility{"proved_empty", {}, "exact_affine_reduction"};
    };
    while (!equalities.empty()) {
        bool addedPivot = false;
        for (auto p = equalities.begin(); p != equalities.end(); ++p) {
            *p = reduce(*p);
            if (p->empty()) continue;
            if (constantPolynomial(*p)) return empty();
            const bool affine = std::all_of(p->begin(), p->end(), [](const auto& term) {
                return degree(term.first) <= 1;
            });
            if (!affine) continue;
            // Division has removed all earlier leading variables. Distinct
            // linear leading monomials are relatively prime, so this list
            // is already a Groebner basis of the affine equations.
            affineBasis.push_back(ring.monic(*p));
            equalities.erase(p);
            addedPivot = true;
            break;
        }
        if (!addedPivot) break;
    }
    std::vector<Polynomial> nonzeroRestrictions;
    const auto contradicted = [&](const ParameterGuards& current) {
        for (const auto& guard : current) {
            if (guard.relation != "nonzero") continue;
            const auto remainder = reduce(guard.polynomial);
            if (remainder.empty()) return true;
            if (constantPolynomial(remainder)) continue;
            auto monic = ring.monic(remainder);
            if (std::any_of(equalities.begin(), equalities.end(), [&](const auto& equation) {
                    return !equation.empty() && ring.monic(equation) == monic;
                })) return true;
            if (std::find(nonzeroRestrictions.begin(), nonzeroRestrictions.end(), monic) ==
                nonzeroRestrictions.end()) nonzeroRestrictions.push_back(std::move(monic));
        }
        return false;
    };
    if (contradicted(inherited) || contradicted(guards)) return empty();

    std::vector<Rational> point(ring.ids.size(), 0);
    const auto rationalWitness = [&](std::vector<Rational> sample) -> std::vector<std::string> {
        for (auto it = affineBasis.rbegin(); it != affineBasis.rend(); ++it) {
            const auto& leading = it->rbegin()->first;
            const auto where = std::find(leading.begin(), leading.end(), 1);
            const auto pivot = static_cast<std::size_t>(where - leading.begin());
            sample[pivot] -= exactAt(ring, *it, sample);
            checkCoefficient(sample[pivot]);
        }
        const auto holds = [&](const auto& current) {
            return std::all_of(current.begin(), current.end(), [&](const auto& guard) {
                return matrixGuardHolds(guard.relation, exactAt(ring, guard.polynomial, sample));
            });
        };
        if (!holds(inherited) || !holds(guards)) return {};
        std::vector<std::string> witness;
        for (const auto& coordinate : sample) witness.push_back(coordinate.str());
        return witness;
    };
    for (const int value : {0, 1, -1, 2, -2}) {
        std::fill(point.begin(), point.end(), value);
        if (auto witness = rationalWitness(point); !witness.empty())
            return {"proved_nonempty", std::move(witness), "exact_rational_witness"};
    }
    std::fill(point.begin(), point.end(), 0);
    for (auto& coordinate : point) {
        for (const int value : {1, -1, 2, -2}) {
            coordinate = value;
            if (auto witness = rationalWitness(point); !witness.empty())
                return {"proved_nonempty", std::move(witness), "exact_rational_witness"};
        }
        coordinate = 0;
    }
    if (std::all_of(equalities.begin(), equalities.end(), [](const auto& p) { return p.empty(); })) {
        // A finite union of proper polynomial zero sets cannot cover a
        // real affine space. The remaining nonzero tests all have
        // nonzero restrictions on that space.
        return {"proved_nonempty", {}, "nonzero_polynomials_on_affine_space"};
    }
#ifdef PENTA_HAVE_FLINT
    // A factor common to an equation and a nonzero restriction cannot
    // vanish on this locus. Verified GCD cofactors can therefore saturate
    // a single equation by the excluded factors, including repeated ones.
    const auto withinSaturationBudget = [](const Polynomial& p) {
        return p.size() <= 64 && std::all_of(p.begin(), p.end(), [](const auto& term) {
            return degree(term.first) <= 12;
        });
    };
    unsigned gcdBudget = 32;
    for (auto equation : equalities) {
        if (equation.empty() || !withinSaturationBudget(equation)) continue;
        for (const auto& exclusion : nonzeroRestrictions) {
            if (!withinSaturationBudget(exclusion)) continue;
            for (;;) {
                if (gcdBudget == 0) return {"unresolved", {}, "nonlinear_equalities"};
                --gcdBudget;
                auto cofactors = checkedFlintGcdCofactors(ring, equation, exclusion);
                if (constantPolynomial(cofactors.common)) break;
                if (constantPolynomial(cofactors.left))
                    return {"proved_empty", {}, "exact_saturation_by_excluded_factors"};
                equation = std::move(cofactors.left);
            }
        }
    }
#endif
    return {"unresolved", {}, "nonlinear_equalities"};
}

std::optional<ParameterFeasibility> assessParameterGraph(Ring& ring,const ParameterGuards& guards,
    const ParameterGuards& inherited,std::size_t& allowance) {
    if(allowance==0||ring.ids.size()>5||guards.size()+inherited.size()>24)return {};
    auto children=Json::array();
    std::vector<feasibility::SourceAtom> atoms;
    const auto append=[&](const auto& entries) {
        for(const auto& guard:entries) {
            std::string_view op;
            if(guard.relation=="zero")op="eq";
            else if(guard.relation=="nonzero")op="ne";
            else if(guard.relation=="nonnegative")op="ge";
            else if(guard.relation=="branch")op="gt";
            else if(guard.relation=="positive")op="gt";
            else return false;
            const auto graph=expressionGraph(ring.context,ring.expression(guard.polynomial));
            atoms.push_back({{{std::string(op),graph}},false,false});
            children.push_back({{"op",op}});
        }
        return true;
    };
    if(!append(inherited)||!append(guards)||children.empty())return {};
    const Json condition={{"op","and"},{"operands",std::move(children)}};
    const std::set<std::string> variables(ring.ids.begin(),ring.ids.end());
    auto verified=feasibility::polynomial_chart::assess(ring.context,condition,atoms,variables,allowance);
    if((!verified||verified->at("status")=="unknown")&&variables.size()>=2&&variables.size()<=3&&allowance) {
        try {
            ScalarContext sharedBudget(false,[&](std::size_t units){
                if(units>allowance)throw feasibility::polynomial_chart::LimitsReached{};
                allowance-=units;
                ring.context.tick(units);
            });
            verified=feasibility::bivariate::assess(sharedBudget,condition,atoms,variables);
        } catch(const feasibility::polynomial_chart::LimitsReached&) {
            return {};
        }
    }
    if(!verified)return {};
    const auto evidence=verified->at("evidence").get<std::string>();
    if(verified->at("status")=="contradictory")
        return ParameterFeasibility{"proved_empty",{},evidence};
    if(verified->at("status")!="feasible")return {};
    auto& witness=verified->at("witness");
    std::vector<std::string> point;
    if(witness.at("kind")=="rational_tuple")
        for(const auto& symbol:ring.ids)point.push_back(witness.at("assignment").at(symbol).get<std::string>());
    verified->erase("cells");
    return ParameterFeasibility{"proved_nonempty",std::move(point),evidence,std::move(*verified)};
}

Polynomial parameterDenominatorLcm(Ring& ring, const Polynomial& a, const Polynomial& b) {
    if (constantPolynomial(a)) return b;
    if (constantPolynomial(b)) return a;
    if (ring.ids.size() == 1)
        return ring.multiply(a, ring.exactQuotient(b, ring.gcd(a, b)));
#ifdef PENTA_HAVE_FLINT
    const auto cofactors = checkedFlintGcdCofactors(ring, a, b);
    return ring.monic(ring.multiply(a, cofactors.right));
#else
    throw Error(4, "Multivariate rational rank cases require the optional native FLINT backend.");
#endif
}

struct CramerCertificate {
    std::vector<Polynomial> components;
    std::vector<Polynomial> residuals;
};

CramerCertificate parameterCramer(Ring& ring, const ParameterTable& input, std::size_t columns,
                                   const ParameterPivot& pivot, std::size_t sourceColumn, bool kernel) {
    auto certificate = CramerCertificate{std::vector<Polynomial>(columns, ring.zero()), {}};
    // For a kernel column, put Delta in its free coordinate and -Cramer_i in
    // the pivot coordinates. For a particular solution, keep +Cramer_i and
    // zero free coordinates. Both yield determinantal remainder identities.
    if (kernel) certificate.components[sourceColumn] = pivot.determinant;
    for (const auto col : pivot.cols) {
        auto replacing = pivot.cols;
        const auto where = std::find(replacing.begin(), replacing.end(), col);
        *where = sourceColumn;
        const auto value = parameterMinor(ring, input, pivot.rows, replacing);
        ring.addScaled(certificate.components[col], value, {}, kernel ? -1 : 1);
    }

    auto expandedCols = pivot.cols;
    expandedCols.push_back(sourceColumn);
    for (std::size_t row = 0; row < input.size(); ++row) {
        auto residual = kernel ? ring.zero() : ring.multiply(pivot.determinant, input[row][sourceColumn]);
        for (std::size_t col = 0; col < columns; ++col) {
            const auto term = ring.multiply(input[row][col], certificate.components[col]);
            ring.addScaled(residual, term, {}, kernel ? 1 : -1);
        }
        auto expandedRows = pivot.rows;
        expandedRows.push_back(row);
        const auto expected = parameterMinor(ring, input, expandedRows, expandedCols);
        if (residual != expected)
            throw Error(4, "The Cramer certificate failed its exact extended-minor identity.");
        certificate.residuals.push_back(std::move(residual));
    }
    return certificate;
}

class ParameterMatrixCases {
public:
    ParameterMatrixCases(Ring& ring, const Json& request, bool rationalCoefficients = false)
        : ring_(ring), report_(ring, request),
          rows_(dimension(request, "rows")), cols_(dimension(request, "columns")),
          augmented_(augmentation(request)), rationalCoefficients_(rationalCoefficients),
          point_(exactCasePoint(ring, request, ring.ids.size())) {
        if (ring.context.approximate() || ring.context.complex())
            throw Error(1, "Linear-system cases need exact coefficients and real parameters.");
        if (rationalCoefficients_) requireRationalFunctionParameters(ring);

        const auto width = cols_ + static_cast<std::size_t>(augmented_);
        const auto& entries = request.at("entries");
        if (!entries.is_array() || entries.size() != rows_ * width)
            throw Error(1, "Linear-system cases need rows-by-columns coefficients, with one extra input column when augmented=1.");
        const auto values = rationalCoefficients_ ? clearRowDenominators(entries, width)
                                                 : ring_.polynomials(entries, rows_ * width);
        readInheritedDomain();

        input_.resize(rows_);
        for (std::size_t row = 0; row < rows_; ++row)
            for (std::size_t col = 0; col < width; ++col) {
                const auto& entry = values[row * width + col];
                input_[row].push_back(point_ ? ring_.constant(exactAt(ring_, entry, *point_)) : entry);
            }
    }

    Json run() {
        if (point_) {
            for (const auto& guard : inherited_) {
                if (!matrixGuardHolds(guard.relation, exactAt(ring_, guard.polynomial, *point_))) {
                    auto result = finish();
                    result["text"] = "The point is outside a required parameter domain.";
                    result["latex"] = "\\text{The point is outside a required parameter domain.}";
                    result["domain_status"] = "excluded";
                    return result;
                }
            }
        }
        ParameterGuards previous;
        for (auto rank = std::min(rows_, cols_); rank > 0; --rank) {
            for (const auto& pivot : parameterPivots(ring_, input_, cols_, rank)) {
                if (constantPolynomial(pivot.determinant)) {
                    emitPivot(previous, pivot);
                    return finish();
                }
                const auto canonical = ring_.monic(pivot.determinant);
                if (std::any_of(previous.begin(), previous.end(), [&](const auto& guard) {
                        return guard.polynomial == canonical;
                    })) continue;
                auto conditions = previous;
                conditions.push_back({"nonzero", canonical});
                emitPivot(conditions, pivot);
                previous.push_back({"zero", canonical});
            }
        }
        emitPivot(previous, {{}, {}, ring_.constant(1)});
        return finish();
    }

private:
    // A polynomial row is equivalent to the rational one wherever every input
    // denominator is nonzero. Use a monic LCM to avoid multiplying shared factors.
    std::vector<Polynomial> clearRowDenominators(const Json& entries, std::size_t width) {
        std::vector<Polynomial> values;
        values.reserve(entries.size());
        for (std::size_t row = 0; row < rows_; ++row) {
            std::vector<Ring::Fraction> rationalRow;
            rationalRow.reserve(width);
            auto scale = ring_.constant(1);
            for (std::size_t col = 0; col < width; ++col) {
                auto fraction = readRationalFunction(ring_, entries.at(row * width + col));
                scale = parameterDenominatorLcm(ring_, scale, fraction.denominator);
                rationalRow.push_back(std::move(fraction));
            }
            for (const auto& [numerator, denominator] : rationalRow)
                values.push_back(ring_.multiply(numerator, ring_.exactQuotient(scale, denominator)));
            rowMultipliers_.push_back(std::move(scale));
        }
        return values;
    }

    void readInheritedDomain() {
        const auto appendNonzero = [&](const Polynomial& expression) {
            if (expression.empty())
                throw Error(2, "A rational system has an identically zero required denominator.");
            if (constantPolynomial(expression)) return;
            auto monic = ring_.monic(expression);
            if (std::none_of(inherited_.begin(), inherited_.end(), [&](const auto& guard) {
                    return guard.polynomial == monic;
                }))
                inherited_.push_back({"nonzero", std::move(monic)});
        };
        for (const auto& guard : ring_.context.conditions()) {
            const auto expression = expressionGraph(ring_.context, guard.expression);
            if (!rationalCoefficients_) {
                inherited_.push_back({guard.relation, ring_.fromGraph(expression)});
                continue;
            }
            if (guard.relation != "nonzero")
                throw Error(1, "Rational system cases support inherited polynomial and rational nonzero exclusions.");
            const auto fraction = ring_.fraction(expression);
            appendNonzero(fraction.numerator);
            appendNonzero(fraction.denominator);
        }
    }

    static std::size_t dimension(const Json& request, std::string_view name) {
        const auto value = request.find(name);
        if (value == request.end() || !value->is_number_integer() ||
            *value < 1 || *value > 4)
            throw Error(1, "Use integer rows and columns options in 1..4 for linear_system_cases.");
        return value->get<std::size_t>();
    }

    static bool augmentation(const Json& request) {
        const auto value = request.find("augmented");
        if (value == request.end()) return false;
        if (!value->is_number_integer() || (*value != 0 && *value != 1))
            throw Error(1, "The augmented option must be 0 or 1.");
        return *value == 1;
    }

    static MatrixIndices oneBased(MatrixIndices indices) {
        for (auto& index : indices) ++index;
        return indices;
    }

    Json renderGuards(const ParameterGuards& guards) {
        auto output = Json::array();
        for (const auto& guard : guards)
            output.push_back(report_.condition(guard.relation, guard.polynomial));
        return output;
    }

    std::optional<ParameterFeasibility> feasible(const ParameterGuards& guards) {
        if (point_) {
            std::vector<std::string> witness;
            for (const auto& coordinate : *point_) witness.push_back(coordinate.str());
            return ParameterFeasibility{"proved_nonempty", std::move(witness)};
        }
        auto result = rationalCoefficients_ && ring_.ids.size() > 1
            ? multivariateRationalFeasibility(ring_, guards, inherited_)
            : parameterFeasibility(ring_, guards, inherited_);
        if (result.status == "unresolved" && ring_.ids.size() > 1)
            if(auto graph=assessParameterGraph(ring_,guards,inherited_,graphAllowance_))result=std::move(*graph);
        if (result.status == "proved_empty") return {};
        return result;
    }

    std::size_t appendColumn(std::vector<Polynomial> vector, const ParameterPivot& pivot) {
        if (columns_.size() == 768)
            throw Error(7, "The conditional matrix exceeded 768 certificate columns.");
        if (point_) {
            const auto inverse = Rational(1) / constantCoefficient(pivot.determinant);
            for (auto& entry : vector) entry = ring_.constant(constantCoefficient(entry) * inverse);
        }
        columns_.push_back(std::move(vector));
        return columns_.size();
    }

    void appendBranch(const ParameterGuards& guards, const ParameterPivot& pivot, const Json& kernel,
                      std::string_view system, const ParameterFeasibility& feasibility,
                      const CramerCertificate* particular = nullptr) {
        if (++branches_ > 256) throw Error(7, "The conditional matrix exceeded 256 report branches.");
        const auto rank = pivot.cols.size();
        const auto nullity = cols_ - rank;
        std::string summary = "Rank " + std::to_string(rank) + ", nullity " + std::to_string(nullity);
        if (augmented_) summary += ", " + std::string(system);
        auto conditions = renderGuards(guards);
        if (rationalCoefficients_ && !point_) {
            auto domain = renderGuards(inherited_);
            for (auto& condition : conditions) domain.push_back(std::move(condition));
            conditions = std::move(domain);
        }
        Json branch{{"conditions", std::move(conditions)}, {"summary", summary}, {"rank", rank},
                    {"nullity", nullity}, {"pivot_rows", oneBased(pivot.rows)}, {"pivot_columns", oneBased(pivot.cols)},
                    {"pivot_determinant", ring_.source(pivot.determinant)}, {"kernel_columns", kernel},
                    {"kernel_free_coordinate_scale", point_ ? "1" : ring_.source(pivot.determinant)},
                    {"system", system}, {"feasibility", feasibility.status}};
        if (!feasibility.witness.empty()) branch["rational_witness"] = feasibility.witness;
        if (!feasibility.evidence.empty()) branch["feasibility_evidence"] = feasibility.evidence;
        if (!feasibility.graphProof.is_null())branch["feasibility_certificate"]=feasibility.graphProof;
        if (particular) {
            branch["particular_column"] = appendColumn(particular->components, pivot);
            branch["particular_denominator"] = point_ ? "1" : ring_.source(pivot.determinant);
        }
        report_.append(std::move(branch));
    }

    void emitPivot(const ParameterGuards& guards, const ParameterPivot& pivot) {
        const auto feasibility = feasible(guards);
        if (!feasibility) return;
        auto kernel = Json::array();
        for (std::size_t col = 0; col < cols_; ++col) {
            if (std::binary_search(pivot.cols.begin(), pivot.cols.end(), col)) continue;
            auto certificate = parameterCramer(ring_, input_, cols_, pivot, col, true);
            kernel.push_back(appendColumn(std::move(certificate.components), pivot));
        }
        if (!augmented_) {
            appendBranch(guards, pivot, kernel, "homogeneous", *feasibility);
            return;
        }

        auto particular = parameterCramer(ring_, input_, cols_, pivot, cols_, false);
        auto compatible = guards;
        for (const auto& residual : particular.residuals) {
            if (residual.empty()) continue;
            if (constantPolynomial(residual)) {
                if (const auto remaining = feasible(compatible))
                    appendBranch(compatible, pivot, kernel, "inconsistent", *remaining);
                return;
            }
            const auto canonical = ring_.monic(residual);
            if (std::any_of(compatible.begin(), compatible.end(), [&](const auto& prior) {
                    return prior.relation == "zero" && prior.polynomial == canonical;
                })) continue;
            auto inconsistent = compatible;
            inconsistent.push_back({"nonzero", canonical});
            if (const auto branch = feasible(inconsistent))
                appendBranch(inconsistent, pivot, kernel, "inconsistent", *branch);
            compatible.push_back({"zero", canonical});
        }
        if (const auto branch = feasible(compatible))
            appendBranch(compatible, pivot, kernel, "consistent", *branch, &particular);
    }

    Json finish() {
        std::vector<Polynomial> flat;
        for (std::size_t row = 0; row < cols_; ++row)
            for (const auto& column : columns_)
                flat.push_back(column[row]);
        auto answer = result(ring_, flat, "exact_determinantal_certificates", "complete_for_declared_scope");
        answer["parameters"] = ring_.ids;
        answer["rows"] = cols_;
        answer["columns"] = columns_.size();
        answer["coefficient_rows"] = rows_;
        answer["coefficient_columns"] = cols_;
        answer["augmented"] = augmented_;
        answer["input_domain"] = renderGuards(inherited_);
        answer["specialized"] = point_.has_value();
        if (point_) {
            answer["specialization"] = std::vector<std::string>{};
            for (const auto& coordinate : *point_) answer["specialization"].push_back(coordinate.str());
            answer["conditions"] = Json::array();
            answer["domain_status"] = "in_domain";
        }
        answer["scope"] =
            "Rank cases use the first nonzero minor in descending order, with a rank-zero branch when all minors vanish. "
            "Kernel and particular columns are valid on their listed branch; divide a particular column by its stated denominator. "
            "For an augmented system the residual minors distinguish consistency. Feasibility may remain unresolved for multivariate guards.";
        if (rationalCoefficients_) {
            answer["coefficient_domain"] = ring_.ids.size() == 1 ? "Q(parameter)" : "Q(parameters)";
            answer["domain_status"] = point_ ? "in_domain" : "partitioned";
            answer["row_multipliers"] = {{"entries", ring_.sources(rowMultipliers_)}, {"rows", rows_}, {"columns", 1}};
            answer["scope"] =
                "The original denominator exclusions apply to every case. Multiplying each row by its listed nonzero "
                "factor yields an equivalent polynomial system. ";
            answer["scope"] = answer["scope"].get<std::string>() + (ring_.ids.size() == 1
                ? "All exceptional real branches are checked using exact Sturm counts."
                : "The rank loci have exact determinantal certificates. Branch feasibility uses affine reduction, "
                  "exact rational witnesses and verified polynomial graphs with Sturm signs. Other nonlinear "
                  "real feasibility may remain unresolved.");
        }
        auto rendered = report_.finish(std::move(answer));
        if (rationalCoefficients_) {
            const auto& cases = rendered["cases"];
            const int rank = cases.empty() ? -1 : cases.front().at("rank").get<int>();
            rendered["generic_rank"] = point_ ? -1 : rank;
            rendered["specialized_rank"] = point_ ? rank : -1;
            rendered["case_count"] = cases.size();
            rendered["unresolved_feasibility_count"] = std::count_if(cases.begin(), cases.end(), [](const auto& branch) {
                return branch.at("feasibility") == "unresolved";
            });
        }
        if (point_ && !rendered["cases"].empty()) {
            std::string pointText = "At parameter point (";
            std::string pointLatex = "\\text{At parameter point }\\left(";
            for (std::size_t i = 0; i < point_->size(); ++i) {
                if (i) {
                    pointText += ", ";
                    pointLatex += ",\\,";
                }
                pointText += point_->at(i).str();
                pointLatex += ring_.context.latex(ring_.context.rational(point_->at(i).str()));
            }
            const auto summary = rendered["cases"][0].at("summary").get<std::string>();
            rendered["text"] = pointText + ")  " + summary;
            rendered["latex"] = pointLatex + "\\right)\\quad\\text{" + summary + '}';
        }
        return rendered;
    }

    Ring& ring_;
    CaseReport report_;
    const std::size_t rows_, cols_;
    const bool augmented_, rationalCoefficients_;
    const std::optional<std::vector<Rational>> point_;
    ParameterTable input_;
    ParameterGuards inherited_;
    std::vector<Polynomial> rowMultipliers_;
    std::vector<std::vector<Polynomial>> columns_;
    std::size_t branches_ = 0;
    std::size_t graphAllowance_ = 240'000;
};

Json parameterLinearSystemCases(Ring& ring, const Json& request, bool rationalCoefficients = false) {
    return ParameterMatrixCases(ring, request, rationalCoefficients).run();
}

