#pragma once

#include "numeric_api.h"
#include "symbolic_core.hpp"
#include "symbolic/predicate_contract.hpp"

#include <nlohmann/json.hpp>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace penta::symbolic::core {
namespace conditional {
using Json = nlohmann::json;
using Truth = std::optional<bool>;

inline const std::string& text(const Json& source) {
    if (!source.is_string())
        throw Error(1, "A symbolic condition operand must be exact real scalar source.");
    const auto& value = source.get_ref<const std::string&>();
    if (value.empty() || value.size() > predicate::maximumBytes)
        throw Error(7, "A symbolic condition operand exceeds its source limits.");
    return value;
}

inline std::string_view guardRelation(std::string_view source) {
    if (source == "positive" || source == "branch") return "gt";
    if (source == "nonnegative") return "ge";
    if (source == "nonzero") return "ne";
    throw Error(1, "Unsupported real symbolic condition domain guard.");
}

inline void validateSlot(ScalarContext& budget, const Json& slot) {
    budget.tick();
    (void)text(slot.at("entry"));
    const auto& guards = slot.at("guards");
    if (!guards.is_array() || guards.size() > predicate::maximumGuards)
        throw Error(7, "A conditional scalar may have at most 64 domain guards.");
    for (const auto& guard : guards) {
        budget.tick();
        (void)guardRelation(text(guard.at("relation")));
        (void)text(guard.at("expression"));
    }
}

inline Truth propertyTruth(const Json& node) {
    const auto& property = text(node.at("property"));
    const auto& hash = text(node.at("algebra_hash"));
    const auto& evidence = text(node.at("evidence"));
    const auto& truth = text(node.at("truth"));
    if (!predicate::algebraProperty(property) || hash.size()!=64 ||
        hash.find_first_not_of("0123456789abcdef")!=std::string::npos)
        throw Error(1, "An algebra property predicate needs a recognized property and an immutable algebra hash.");
    if (truth=="unknown" && evidence=="unproved") return {};
    if (truth=="true" && evidence=="proved_exact") return true;
    if (truth=="false" && (evidence=="proved_exact" || evidence=="exact_counterexample")) return false;
    throw Error(1, "Invalid exact algebra property evidence in the condition.");
}

inline void validateTree(ScalarContext& budget, const Json& node,
                         std::size_t depth, std::size_t& nodes) {
    budget.tick();
    if (depth > predicate::maximumDepth || ++nodes > predicate::maximumNodes)
        throw Error(7, "A symbolic condition is limited to 128 nodes and depth 16.");
    const auto& operation = text(node.at("op"));
    if (predicate::scalarTest(operation)) {
        validateSlot(budget, node.at("slot"));
        return;
    }
    if (operation == "algebra_property") {
        (void)propertyTruth(node);
        return;
    }
    if (operation == "not") {
        validateTree(budget, node.at("operand"), depth + 1, nodes);
        return;
    }
    if (!predicate::junction(operation))
        throw Error(1, "Unknown symbolic Boolean operation.");
    const auto& operands = node.at("operands");
    if (!operands.is_array() || operands.size() < 2 || operands.size() > predicate::maximumNodes)
        throw Error(1, "A Boolean conjunction or disjunction requires at least two conditions.");
    for (const auto& operand : operands) validateTree(budget, operand, depth + 1, nodes);
}

inline void validatePiecewise(ScalarContext& budget, const Json& piecewise) {
    const auto& branches = piecewise.at("branches");
    if (!branches.is_array() || branches.empty() || branches.size() > predicate::maximumBranches)
        throw Error(1, "A piecewise expression requires 1 to 16 guarded branches.");
    std::size_t nodes = 0;
    for (const auto& branch : branches) {
        validateTree(budget, branch.at("condition"), 1, nodes);
        validateSlot(budget, branch.at("value"));
    }
    if (piecewise.contains("otherwise")) validateSlot(budget, piecewise.at("otherwise"));
}

inline Substitutions parseBindings(ScalarContext& context, const Json& bindings) {
    if (!bindings.is_object() || bindings.size() > predicate::maximumNames)
        throw Error(1, "Supply at most 128 named real symbolic bindings.");
    Substitutions substitutions;
    for (const auto& [name, source] : bindings.items()) {
        context.variable(name);
        Expr value;
        if (source.is_number_integer() || source.is_number_unsigned())
            value = context.rational(source.dump());
        else if (source.is_number_float())
            value = context.storedBinary64(source.get<double>());
        else
            value = context.simplify(context.parse(text(source)));
        if (context.approximate() || !context.exact(value) ||
            !context.symbols(value).empty() || !context.conditions().empty())
            throw Error(1, "Each conditional binding must be a closed exact real expression or a finite stored numerical value.");
        substitutions.emplace(name, std::move(value));
    }
    return substitutions;
}

struct Specialized {
    Truth domain;
    std::string entry;
};

inline Specialized specializeScalar(ScalarContext& budget, const Json& slot, const Json& bindings,
                                    std::string_view relation = {}) {
    ScalarContext context(false, [&](std::size_t amount) { budget.tick(amount); });
    const auto substitutions = parseBindings(context, bindings);
    try {
        // Every slot uses its own scalar context. Guarded simplifications from
        // one condition or branch cannot become assumptions for its siblings.
        auto expression = context.parse(text(slot.at("entry")));
        for (const auto& guard : slot.at("guards"))
            context.condition(text(guard.at("relation")), context.parse(text(guard.at("expression"))));
        const auto sourceGuards = context.conditions();
        context.clearConditions();

        std::vector<Condition> specializedGuards;
        for (const auto& guard : sourceGuards)
            specializedGuards.push_back({guard.relation, context.substitute(guard.expression, substitutions)});
        expression = context.simplify(context.substitute(expression, substitutions));
        specializedGuards.insert(specializedGuards.end(), context.conditions().begin(), context.conditions().end());
        context.clearConditions();

        if (context.approximate() || !context.exact(expression))
            throw Error(1, "Symbolic conditions and branches currently require exact real expressions.");
        bool unresolved = false;
        for (const auto& guard : specializedGuards) {
            context.tick();
            const auto result = context.compareRealToZero(guard.expression, guardRelation(guard.relation));
            if (result == false) return {relation.empty() ? Truth(false) : Truth(), {}};
            unresolved = unresolved || !result.has_value();
        }
        if (unresolved) return {std::nullopt, {}};
        if (relation.empty()) return {true, context.source(expression)};
        return {context.compareRealToZero(expression, relation), {}};
    } catch (const Error& error) {
        if (error.status == PENTA_NUMERIC_DOMAIN || error.status == PENTA_NUMERIC_DIVISION)
            return {relation.empty() ? Truth(false) : Truth(), {}};
        throw;
    }
}

inline Truth evaluateTree(ScalarContext& budget, const Json& node, const Json& bindings) {
    budget.tick();
    const auto& operation = text(node.at("op"));
    if (predicate::scalarTest(operation)) {
        const auto relation = operation == "defined" ? std::string_view{} : std::string_view(operation);
        return specializeScalar(budget, node.at("slot"), bindings, relation).domain;
    }
    if (operation == "algebra_property") return propertyTruth(node);
    if (operation == "not") {
        const auto value = evaluateTree(budget, node.at("operand"), bindings);
        return value ? Truth(!*value) : Truth();
    }
    const bool isAnd = operation == "and";
    bool unknown = false;
    for (const auto& operand : node.at("operands")) {
        const auto value = evaluateTree(budget, operand, bindings);
        if (value && *value != isAnd) return !isAnd;
        unknown = unknown || !value.has_value();
    }
    return unknown ? Truth() : Truth(isAnd);
}

inline Json branchResult(ScalarContext& budget, const Json& slot, const Json& bindings,
                         std::size_t branch, std::string_view status) {
    const auto selected = specializeScalar(budget, slot, bindings);
    if (!selected.domain) status = "unresolved";
    else if (!*selected.domain) status = "undefined";
    return {{"status", status}, {"branch", branch}, {"has_value", !selected.entry.empty()},
            {"entry", selected.entry}};
}
}

inline std::optional<nlohmann::json> executePredicates(ScalarContext& context,
                                                       const nlohmann::json& request,
                                                       std::string_view action) {
    using namespace conditional;
    if (action != "symbolic_condition_validate" && action != "symbolic_condition_truth" &&
        action != "symbolic_piecewise_validate" && action != "symbolic_piecewise_select")
        return {};
    if (context.complex() || context.approximate())
        throw Error(1, "Conditional evaluation supports only the exact real domain.");
    const auto bindings = request.value("bindings", Json::object());
    if (action == "symbolic_condition_validate" || action == "symbolic_condition_truth") {
        const auto& node = request.at("condition");
        std::size_t nodes = 0;
        validateTree(context, node, 1, nodes);
        if (action == "symbolic_condition_validate") return Json::object();
        // Validate all supplied bindings once even when Boolean evaluation
        // can short-circuit before visiting an atom.
        (void)parseBindings(context, bindings);
        const auto truth = evaluateTree(context, node, bindings);
        return Json{{"truth", truth ? (*truth ? "true" : "false") : "unknown"}};
    }
    const auto& piecewise = request.at("piecewise");
    validatePiecewise(context, piecewise);
    if (action == "symbolic_piecewise_validate") return Json::object();
    (void)parseBindings(context, bindings);
    const auto& branches = piecewise.at("branches");
    for (std::size_t index = 0; index < branches.size(); ++index) {
        const auto& branch = branches[index];
        const auto truth = evaluateTree(context, branch.at("condition"), bindings);
        if (!truth) return Json{{"status", "unresolved"}, {"branch", index + 1}, {"has_value", false}};
        if (*truth) return branchResult(context, branch.at("value"), bindings, index + 1, "selected");
    }
    if (piecewise.contains("otherwise"))
        return branchResult(context, piecewise.at("otherwise"), bindings, 0, "otherwise");
    return Json{{"status", "no_match"}, {"branch", 0}, {"has_value", false}};
}
}
