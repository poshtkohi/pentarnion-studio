// Included in the rational polynomial implementation after the Sturm helpers.
namespace feasibility {

constexpr unsigned maximumDegree = 32;
constexpr std::size_t maximumPolynomials = 128;

struct SourceAtom {
    // The comparison comes after its domain guards.
    std::vector<std::pair<std::string, Json>> tests;
    bool undefined = false;
    bool domainOnly = false;
};

struct FractionSign {
    std::size_t numerator;
    std::size_t denominator;
    int orientation = 1;
};

struct SignTest {
    std::string relation;
    FractionSign value;
};

struct Atom {
    std::vector<SignTest> tests;
    bool undefined = false;
    bool domainOnly = false;
};

enum class CellTruth { False, True, Undefined, Unproved };

int signOf(const Rational& value) { return value < 0 ? -1 : value > 0 ? 1 : 0; }

bool relationHolds(std::string_view relation, int sign) {
    if (relation == "eq") return sign == 0;
    if (relation == "ne") return sign != 0;
    if (relation == "gt") return sign > 0;
    if (relation == "ge") return sign >= 0;
    if (relation == "lt") return sign < 0;
    if (relation == "le") return sign <= 0;
    throw Error(4, "Invalid compiled symbolic feasibility relation.");
}

SourceAtom parseAtom(ScalarContext& budget, const Json& node, const Json& bindings) {
    ScalarContext own(false, [&](std::size_t amount) { budget.tick(amount); });
    const auto substitutions = conditional::parseBindings(own, bindings);
    const auto& slot = node.at("slot");
    const bool domainOnly = node.at("op") == "defined";
    try {
        auto expression = own.parse(conditional::text(slot.at("entry")));
        for (const auto& guard : slot.at("guards"))
            own.condition(conditional::text(guard.at("relation")),
                          own.parse(conditional::text(guard.at("expression"))));
        const auto initial = own.conditions();
        own.clearConditions();

        std::vector<Condition> guards;
        guards.reserve(initial.size());
        for (const auto& guard : initial)
            guards.push_back({guard.relation, own.substitute(guard.expression, substitutions)});
        expression = own.substitute(expression, substitutions);
        guards.insert(guards.end(), own.conditions().begin(), own.conditions().end());
        own.clearConditions();

        const auto exactGraph = [&](const Expr& entry) {
            if (own.approximate() || !own.exact(entry))
                throw Error(1, "Feasibility requires exact real rational functions.");
            return expressionGraph(own, entry);
        };
        SourceAtom result{{},false,domainOnly};
        for (const auto& guard : guards)
            result.tests.emplace_back(conditional::guardRelation(guard.relation), exactGraph(guard.expression));
        result.tests.emplace_back(conditional::text(node.at("op")), exactGraph(expression));
        return result;
    } catch (const Error& failure) {
        if (failure.status == PENTA_NUMERIC_DOMAIN || failure.status == PENTA_NUMERIC_DIVISION)
            return {{},true,domainOnly};
        throw;
    }
}

void collectSourceAtoms(ScalarContext& context, const Json& node, const Json& bindings,
                        std::vector<SourceAtom>& output) {
    const auto& operation = conditional::text(node.at("op"));
    if (predicate::scalarTest(operation)) {
        output.push_back(parseAtom(context, node, bindings));
    } else if (operation == "algebra_property") {
        return;
    } else if (operation == "not") {
        collectSourceAtoms(context, node.at("operand"), bindings, output);
    } else {
        for (const auto& operand : node.at("operands"))
            collectSourceAtoms(context, operand, bindings, output);
    }
}

void collectVariables(ScalarContext& context, const Json& graph, std::set<std::string>& variables) {
    context.tick();
    if (graph.at("kind") == "symbol") variables.insert(graph.at("id").get<std::string>());
    if (const auto arguments = graph.find("args"); arguments != graph.end())
        for (const auto& argument : *arguments) collectVariables(context, argument, variables);
}

template<class AddFraction>
Atom compileAtom(Ring& ring, const SourceAtom& input, AddFraction&& addFraction) {
    if (input.undefined) return {{},true,input.domainOnly};
    Atom result{{},false,input.domainOnly};
    for (const auto& [relation, expression] : input.tests) {
        try {
            auto fraction = ring.fraction(expression);
            if (fraction.denominator.empty()) return {{},true,input.domainOnly};
            result.tests.push_back({relation, addFraction(std::move(fraction))});
        } catch (const Error& failure) {
            if (failure.status == PENTA_NUMERIC_DIVISION || failure.status == PENTA_NUMERIC_DOMAIN)
                return {{},true,input.domainOnly};
            throw;
        }
    }
    return result;
}

struct IsolationInterval {
    Rational left, right;
    std::size_t leftVariations, rightVariations;
};

class SignTable {
public:
    explicit SignTable(Ring& ring) : ring_(ring), rootPolynomial_(ring.constant(1)) {}

    Atom compile(const SourceAtom& input) {
        return compileAtom(ring_, input, [&](Ring::Fraction fraction) {
            return FractionSign{insert(std::move(fraction.numerator)), insert(std::move(fraction.denominator))};
        });
    }

    std::vector<IsolationInterval> isolate() {
        if (constantPolynomial(rootPolynomial_)) return {};
        const auto unionDegree = degree(rootPolynomial_.rbegin()->first);
        const auto sturm = sturmSequence(ring_, rootPolynomial_);
        // Cauchy's bound is strict after the extra unit margin.
        Rational maximum = 0;
        for (const auto& [term, coefficient] : rootPolynomial_)
            if (term != rootPolynomial_.rbegin()->first) maximum = std::max(maximum, Rational(abs(coefficient)));
        const Rational bound = maximum + 2;
        checkCoefficient(bound);
        const auto firstCount = variations(ring_, sturm, -bound);
        const auto lastCount = variations(ring_, sturm, bound);
        if (firstCount < lastCount || firstCount - lastCount > unionDegree)
            throw Error(4, "Feasibility root count exceeds its exact polynomial degree.");

        std::vector<IsolationInterval> pending{{-bound, bound, firstCount, lastCount}}, roots;
        while (!pending.empty()) {
            ring_.context.tick();
            auto interval = std::move(pending.back());
            pending.pop_back();
            const auto count = interval.leftVariations - interval.rightVariations;
            if (count == 0) continue;
            if (count == 1) {
                roots.push_back(std::move(interval));
                continue;
            }
            Rational middle = (interval.left + interval.right) / 2;
            const Rational width = interval.right - interval.left;
            // Endpoints must avoid every root, including rational roots which
            // happen to coincide with a bisection midpoint.
            for (unsigned attempt = 0; atPoint(ring_, rootPolynomial_, middle) == 0; ++attempt) {
                if (attempt > unionDegree) throw Error(4, "Could not find a nonroot feasibility split.");
                middle = interval.left + width * Rational(unionDegree + 2 + attempt) / (3 * (unionDegree + 2));
                checkCoefficient(middle);
            }
            const auto middleCount = variations(ring_, sturm, middle);
            if (middleCount > interval.leftVariations || middleCount < interval.rightVariations)
                throw Error(4, "Feasibility Sturm variations failed monotonicity.");
            pending.push_back({middle, interval.right, middleCount, interval.rightVariations});
            pending.push_back({interval.left, middle, interval.leftVariations, middleCount});
        }
        if (roots.size() != firstCount - lastCount)
            throw Error(4, "Feasibility isolation missed one or more real roots.");
        return roots;
    }

    std::vector<int> at(const Rational& sample) {
        std::vector<int> signs;
        signs.reserve(polynomials_.size());
        for (const auto& polynomial : polynomials_) signs.push_back(signOf(atPoint(ring_, polynomial, sample)));
        return signs;
    }

    std::vector<int> at(const IsolationInterval& root) {
        auto signs = at(root.left);
        for (std::size_t i = 0; i < polynomials_.size(); ++i) {
            if (constantPolynomial(polynomials_[i])) continue;
            auto& sequence = factorSturm_[i];
            if (sequence.empty()) {
                const auto squarefreeCommon = ring_.gcd(polynomials_[i], rootPolynomial_);
                sequence = sturmSequence(ring_, squarefreeCommon);
            }
            const auto left = variations(ring_, sequence, root.left);
            const auto right = variations(ring_, sequence, root.right);
            if (left < right || left - right > 1 || signs[i] == 0)
                throw Error(4, "The signs at a feasibility root could not be certified.");
            if (left != right) signs[i] = 0;
        }
        return signs;
    }

    template<class Visitor>
    void visitCells(Visitor&& visit) {
        const auto rational = [&](const Rational& sample,std::size_t left,std::size_t right) {
            visit(Json{{"kind","rational"},{"sample",sample.str()},{"left_root",left},{"right_root",right}},at(sample));
        };
        const auto roots = isolate();
        if (roots.empty()) { rational(0,0,0); return; }
        rational(roots.front().left,0,1);
        for (std::size_t i = 0; i < roots.size(); ++i) {
            const auto& root = roots[i];
            visit(Json{{"kind","isolated_real_root"},{"index",i+1},
                       {"lower",root.left.str()},{"upper",root.right.str()}},at(root));
            const bool last = i+1 == roots.size();
            const Rational sample = last ? root.right : Rational((root.right+roots[i+1].left)/2);
            rational(sample,i+1,last ? 0 : i+2);
        }
    }

    std::string isolatingPolynomial() { return ring_.source(rootPolynomial_); }
    std::size_t addPolynomial(Polynomial polynomial) { return insert(std::move(polynomial)); }

private:
    std::size_t insert(Polynomial polynomial) {
        const auto previous = std::find(polynomials_.begin(), polynomials_.end(), polynomial);
        if (previous != polynomials_.end()) return static_cast<std::size_t>(previous - polynomials_.begin());
        if (polynomials_.size() >= maximumPolynomials)
            throw Error(7, "Feasibility supports up to 128 distinct numerator and denominator polynomials.");

        if (!constantPolynomial(polynomial)) {
            if (degree(polynomial.rbegin()->first) > maximumDegree)
                throw Error(7, "Feasibility supports polynomials of degree at most 32.");
            const auto squarefree = ring_.exactQuotient(polynomial, ring_.gcd(polynomial, ring_.derivative(polynomial, 0)));
            const auto missing = ring_.exactQuotient(squarefree, ring_.gcd(squarefree, rootPolynomial_));
            if (degree(rootPolynomial_.rbegin()->first) + degree(missing.rbegin()->first) > maximumDegree)
                throw Error(7, "Feasibility supports at most 32 distinct roots over the complex numbers.");
            rootPolynomial_ = ring_.monic(ring_.multiply(rootPolynomial_, missing));
        }
        polynomials_.push_back(std::move(polynomial));
        factorSturm_.emplace_back();
        return polynomials_.size() - 1;
    }

    Ring& ring_;
    Polynomial rootPolynomial_;
    std::vector<Polynomial> polynomials_;
    std::vector<Sturm> factorSturm_;
};

CellTruth evaluateAtom(const Atom& atom, const std::vector<int>& signs) {
    const auto outside = atom.domainOnly ? CellTruth::False : CellTruth::Undefined;
    if (atom.undefined) return outside;
    for (const auto& test : atom.tests) {
        const int denominator = signs[test.value.denominator];
        if (denominator == 0) return outside;
        if (test.relation=="defined") return CellTruth::True;
        const bool truth = relationHolds(test.relation, test.value.orientation * signs[test.value.numerator] * denominator);
        if (&test == &atom.tests.back()) return truth ? CellTruth::True : CellTruth::False;
        if (!truth) return outside;
    }
    throw Error(4, "The compiled feasibility atom lost its comparison.");
}

CellTruth evaluateTree(ScalarContext& context, const Json& node, const std::vector<Atom>& atoms,
                       const std::vector<int>& signs, std::size_t& index) {
    context.tick();
    const auto& operation = conditional::text(node.at("op"));
    if (predicate::scalarTest(operation)) return evaluateAtom(atoms.at(index++), signs);
    if (operation == "algebra_property") {
        const auto value = conditional::propertyTruth(node);
        return !value ? CellTruth::Unproved : *value ? CellTruth::True : CellTruth::False;
    }
    if (operation == "not") {
        const auto operand = evaluateTree(context, node.at("operand"), atoms, signs, index);
        if (operand==CellTruth::True) return CellTruth::False;
        if (operand==CellTruth::False) return CellTruth::True;
        return operand;
    }
    const bool conjunction = operation == "and";
    const auto absorbing = conjunction ? CellTruth::False : CellTruth::True;
    auto result = conjunction ? CellTruth::True : CellTruth::False;
    // Visit all children to keep the traversal aligned with the atom order.
    for (const auto& child : node.at("operands")) {
        const auto value = evaluateTree(context, child, atoms, signs, index);
        if (value==absorbing) result=absorbing;
        if (result==absorbing) continue;
        if (value==CellTruth::Unproved || (value==CellTruth::Undefined && result!=CellTruth::Unproved))
            result=value;
    }
    return result;
}

std::string_view cellTruthLabel(CellTruth truth) {
    switch (truth) {
        case CellTruth::True: return "true";
        case CellTruth::False: return "false";
        case CellTruth::Undefined: return "undefined";
        case CellTruth::Unproved: return "unknown";
    }
    throw Error(4, "Invalid feasibility truth value.");
}

void completeReport(Json& report, std::size_t satisfying, std::size_t undefined, std::size_t unresolved,
                    std::string_view partialCoverage) {
    report["status"] = satisfying ? "feasible" : unresolved ? "unknown" : "contradictory";
    if (unresolved) {
        report["coverage"] = partialCoverage;
        report["evidence"] = satisfying ? "exact_satisfying_witness" : "unchecked";
        report["diagnostic"] = "An algebra property requires exact evidence on one or more sign cells.";
    }
    report["satisfying_cells"] = satisfying;
    report["undefined_cells"] = undefined;
    report["unresolved_cells"] = unresolved;
}

Json unknown(std::string_view diagnostic) {
    return {{"status", "unknown"}, {"execution", "unsupported"}, {"coverage", "unresolved"},
            {"evidence", "unchecked"}, {"diagnostic", diagnostic}, {"variable", ""},
            {"witness", Json::object()}, {"cells", Json::array()}, {"satisfying_cells", 0},
            {"undefined_cells", 0}, {"unresolved_cells", 0}, {"polynomial", ""}};
}

#include "symbolic_affine_feasibility.inc"
#include "symbolic_rational_box_feasibility.inc"
#include "symbolic_polynomial_graph_feasibility.inc"

struct RealQuantifier {
    std::string variable;
    bool existential;
};

namespace bivariate {
std::optional<Json> assess(ScalarContext&,const Json&,const std::vector<SourceAtom>&,
                           const std::set<std::string>&,const std::vector<RealQuantifier>& = {},
                           const std::vector<std::string>& parameters = {});
}

Json quantify(ScalarContext& context,const Json& condition,const std::vector<SourceAtom>& sources,
              const std::set<std::string>& freeNames,const Json& bindings,const Json& projection) {
    if(!projection.is_object()||!projection.contains("prefix")||!projection.at("prefix").is_array()||
       projection.at("prefix").empty()||projection.at("prefix").size()>2||
       projection.contains("parameter")==projection.contains("parameters"))
        throw Error(1,"Supply one or two free parameters and an ordered real quantifier prefix.");
    std::vector<std::string> parameters;
    if(projection.contains("parameters")) {
        const auto& axes=projection.at("parameters");
        if(!axes.is_array()||axes.empty()||axes.size()>2||
           !std::ranges::all_of(axes,[](const auto& axis){return axis.is_string();}))
            throw Error(1,"Supply one or two free real parameter identifiers.");
        parameters=axes.get<std::vector<std::string>>();
    } else {
        if(!projection.at("parameter").is_string())throw Error(1,"The free parameter must be a real identifier.");
        parameters.push_back(projection.at("parameter").get<std::string>());
    }
    if(parameters.size()+projection.at("prefix").size()>3)
        throw Error(1,"The quantified projection supports at most three coordinates altogether.");
    std::set<std::string> coordinates;
    for(const auto& parameter:parameters) {
        (void)context.variable(parameter);
        if(!coordinates.insert(parameter).second)throw Error(1,"Free parameters must be distinct.");
    }
    std::vector<RealQuantifier> prefix;
    for(const auto& item:projection.at("prefix")) {
        if(!item.is_object()||!item.contains("variable")||!item.at("variable").is_string()||
            !item.contains("kind")||(item.at("kind")!="exists"&&item.at("kind")!="forall"))
            throw Error(1,"Each quantified coordinate needs a variable and exists or forall.");
        const auto variable=item.at("variable").get<std::string>();
        (void)context.variable(variable);
        if(!coordinates.insert(variable).second)
            throw Error(1,"The free and quantified coordinates must be distinct.");
        prefix.push_back({variable,item.at("kind")=="exists"});
    }
    for(const auto& coordinate:coordinates)
        if(bindings.contains(coordinate))
            throw Error(1,"A declared projection coordinate cannot also be specialized in the bindings.");
    if(!std::ranges::all_of(freeNames,[&](const auto& name){return coordinates.contains(name);}))
        return unknown("An unbound predicate symbol is outside the declared quantified projection coordinates.");
    if(auto result=bivariate::assess(context,condition,sources,coordinates,prefix,parameters))
        return std::move(*result);
    return unknown("Exact real quantifier projection requires the optional FLINT backend.");
}

Json assessUnboxed(ScalarContext&,const Json&,const std::vector<SourceAtom>&,
                   const std::set<std::string>&,bool);
#include "symbolic_separable_feasibility.inc"

Json assessUnboxed(ScalarContext& context,const Json& condition,const std::vector<SourceAtom>& sources,
                   const std::set<std::string>& names,bool split) {
    try {
        if(split)if(auto exact=separable::assess(context,condition,sources,names))
            return std::move(*exact);
        if (names.size() > 1) {
            try {
                return assessAffine(context, condition, sources, names);
            } catch (const Error& failure) {
                if(failure.status!=PENTA_NUMERIC_ARGUMENT)throw;
                std::size_t allowance=200'000;
                if(auto exact=polynomial_chart::assess(context,condition,sources,names,allowance))
                    return std::move(*exact);
                if(auto exact=bivariate::assess(context,condition,sources,names))
                    return std::move(*exact);
                return unknown("The predicate is outside the supported exact feasibility classes. Bivariate and trivariate lifting require FLINT.");
            }
        }

        const auto variable = names.empty() ? std::string{} : *names.begin();
        Ring ring(context, {{"variables", {names.empty() ? "feasibilityParameter" : variable}}});
        SignTable table(ring);
        std::vector<Atom> atoms;
        atoms.reserve(sources.size());
        for (const auto& source : sources) atoms.push_back(table.compile(source));

        Json report = {{"execution", "completed"}, {"coverage", "complete_univariate_real"},
                       {"evidence", "exact_sturm_sign_partition"}, {"diagnostic", ""},
                       {"variable", variable}, {"polynomial", table.isolatingPolynomial()},
                       {"witness", Json::object()}, {"cells", Json::array()}};
        std::size_t satisfying = 0, undefined = 0, unresolved = 0;
        const auto classify = [&](Json cell, const std::vector<int>& signs) {
            std::size_t index = 0;
            const auto truth = evaluateTree(context, condition, atoms, signs, index);
            cell["truth"] = cellTruthLabel(truth);
            if (truth==CellTruth::True && satisfying++==0) report["witness"]=cell;
            if (truth==CellTruth::Undefined) ++undefined;
            if (truth==CellTruth::Unproved) ++unresolved;
            report["cells"].push_back(std::move(cell));
        };
        table.visitCells([&](Json cell,const std::vector<int>& signs) {
            if (variable.empty()) cell["kind"]="closed";
            classify(std::move(cell),signs);
        });
        completeReport(report, satisfying, undefined, unresolved, "partial_univariate_real");
        return report;
    } catch (const Error& failure) {
        if (failure.status == PENTA_NUMERIC_ARGUMENT) return unknown(failure.what());
        throw;
    }
}

Json assess(ScalarContext& context, const Json& request) {
    const auto& condition = request.at("condition");
    const auto bindings = request.value("bindings", Json::object());
    std::size_t nodeCount = 0;
    conditional::validateTree(context, condition, 1, nodeCount);
    (void)conditional::parseBindings(context, bindings);
    try {
        std::vector<SourceAtom> sources;
        collectSourceAtoms(context, condition, bindings, sources);
        std::set<std::string> names;
        for (const auto& atom : sources)
            for (const auto& test : atom.tests)
                collectVariables(context, test.second, names);
        if(request.contains("projection")) {
            if(request.contains("box"))throw Error(1,"A whole-line quantified projection cannot also carry a finite box.");
            return quantify(context,condition,sources,names,bindings,request.at("projection"));
        }
        if (request.contains("box")) return rational_box::assessBox(context, condition, bindings, sources, names, request);
        return assessUnboxed(context,condition,sources,names,true);
    } catch (const Error& failure) {
        if(failure.status==PENTA_NUMERIC_ARGUMENT)return unknown(failure.what());
        throw;
    }
}

} // namespace feasibility
