#pragma once

#include <QString>
#include <QStringView>
#include <span>

namespace penta::assistant {
struct HelpGroup {
    const char* title;
    const char* description;
    std::span<const char* const> topics;
};

inline constexpr const char* gettingStarted[] = {"PENTA-language", "PENTA-command", "PENTA-order"};
inline constexpr const char* coreProgramming[] = {
    "PENTA-core-programming", "PENTA-core-values", "PENTA-core-control-flow", "PENTA-core-functions", "PENTA-figures",
    "PENTA-core-exceptions", "PENTA-core-filesystem", "PENTA-core-text", "PENTA-core-regex", "PENTA-core-serialization",
    "PENTA-core-collections", "PENTA-core-sequences", "PENTA-core-keyed", "PENTA-core-structured-values",
    "PENTA-core-specialized-collections", "PENTA-core-oop", "PENTA-core-oop-inheritance",
    "PENTA-core-oop-interfaces", "PENTA-native-functions", "PENTA-native-extensions",
    "PENTA-native-extension-sdk"
};
inline constexpr const char* toolboxes[] = {"PENTA-symbolic", "PENTA-ode", "PENTA-pde", "PENTA-optimisation", "PENTA-ml", "PENTA-ml-algebra", "PENTA-ml-tree", "PENTA-parallel", "PENTA-interactive-controls-animation", "PENTA-lean-proof"};
inline constexpr const char* research[] = {"PENTA-research", "PENTA-stage-a", "PENTA-stage-b", "PENTA-stage-c",
                                            "PENTA-stage-d", "PENTA-stage-e", "PENTA-stage-f"};
inline constexpr const char* studioTools[] = {"PENTA-copilot"};
inline constexpr const char* symbolicLessons[] = {"PENTA-symbolic-declarations", "PENTA-symbolic-odes",
                                                  "PENTA-symbolic-charts", "PENTA-symbolic-advanced"};
inline constexpr const char* odeTopics[] = {"PENTA-ode-first-solve", "PENTA-ode-methods", "PENTA-ode-events",
                                           "PENTA-ode-output", "PENTA-ode-models"};
inline constexpr const char* pdeTopics[] = {"PENTA-pde-diffusion", "PENTA-pde-flux", "PENTA-pde-finite-elements"};
inline constexpr const char* optimisationTopics[] = {"PENTA-optimisation-local-and-constrained",
    "PENTA-optimisation-fitting", "PENTA-optimisation-global-and-evolution"};
inline constexpr const char* parallelTopics[] = {"PENTA-parallel-indexed", "PENTA-parallel-live",
    "PENTA-parallel-checkpoint", "PENTA-parallel-reduction"};

struct HelpSubtopics {
    const char* parent;
    const char* heading;
    std::span<const char* const> topics;
};
inline constexpr HelpSubtopics helpSubtopics[] = {
    {"PENTA-symbolic", "Lessons", symbolicLessons},
    {"PENTA-ode", "Topics", odeTopics},
    {"PENTA-pde", "Topics", pdeTopics},
    {"PENTA-optimisation", "Topics", optimisationTopics},
    {"PENTA-parallel", "Topics", parallelTopics}
};

inline const HelpSubtopics* helpChildren(QStringView parent) {
    for (const auto& group : helpSubtopics)
        if (parent == QLatin1StringView(group.parent)) return &group;
    return nullptr;
}

inline constexpr HelpGroup helpGroups[] = {
    {"Getting Started", "Language basics, scripts, and how Studio represents algebra.", gettingStarted},
    {"Core Programming", "Typed values, control flow, functions, figures, errors, files, data structures, and classes.", coreProgramming},
    {"Toolboxes", "Symbolic computing, differential equations, optimisation, machine learning, parallel work, and more.", toolboxes},
    {"Advanced Research", "Exact arithmetic, algebraic classification, differential structure, and validated solvers.", research},
    {"Studio Tools", "Context sharing and reviewed changes with Copilot.", studioTools}
};

struct HelpCommandGroup {
    const char* title;
    const char* primaryNames;
};
inline constexpr HelpCommandGroup helpCommandGroups[] = {
#include "help_command_groups.inc"
};

inline QString commandPrimaryName(QStringView aliases) {
    const auto separator = aliases.indexOf(QLatin1Char('|'));
    return aliases.left(separator < 0 ? aliases.size() : separator).trimmed().toString();
}

inline QString objectProgrammingKeyword(QStringView term) {
    if (term == u"class" || term == u"OOP" || term == u"constructor" || term == u"this" ||
        term == u"static" || term == u"public" || term == u"private")
        return QStringLiteral("PENTA-core-oop");
    if (term == u"extends" || term == u"abstract" || term == u"virtual" || term == u"override" ||
        term == u"super" || term == u"protected" || term == u"inheritance" || term == u"final")
        return QStringLiteral("PENTA-core-oop-inheritance");
    if (term == u"interface" || term == u"interfaces" || term == u"implements")
        return QStringLiteral("PENTA-core-oop-interfaces");
    return {};
}

inline QString coreUtilityKeyword(QStringView term) {
    if (term == u"try" || term == u"catch" || term == u"throw" || term == u"error")
        return QStringLiteral("PENTA-core-exceptions");
    if (term == u"serialize" || term.startsWith(u"serialize."))
        return QStringLiteral("PENTA-core-serialization");
    if (term == u"minimize" || term == u"lsqfit" || term == u"lsqnonlin" ||
        term == u"curvefit" || term == u"odefit" || term == u"evolve")
        return QStringLiteral("PENTA-optimisation");
    if (term == u"ode" || term == u"odesolve")
        return QStringLiteral("PENTA-ode");
    if (term == u"deval" || term == u"odestats" || term == u"odewindow")
        return QStringLiteral("PENTA-ode-output");
    if (term == u"odeevents")
        return QStringLiteral("PENTA-ode-events");
    if (term == u"odesens" || term == u"odeadjoint")
        return QStringLiteral("PENTA-ode-models");
    if (term == u"pdesolve" || term == u"pdesolve2" || term == u"pdeflux" ||
        term == u"femsolve" || term == u"femsolve3")
        return QStringLiteral("PENTA-pde");
    if (term == u"text" || term.startsWith(u"text."))
        return QStringLiteral("PENTA-core-text");
    if (term == u"regex" || term.startsWith(u"regex."))
        return QStringLiteral("PENTA-core-regex");
    if (term == u"fs" || term == u"path" || term.startsWith(u"fs."))
        return QStringLiteral("PENTA-core-filesystem");
    return {};
}

inline QString nativeWorkflowKeyword(QStringView term) {
    const auto query = term.trimmed().toString().toLower();
    if (query == QStringLiteral("native") || query == QStringLiteral("native function"))
        return QStringLiteral("PENTA-native-functions");
    if (query == QStringLiteral("extension") || query == QStringLiteral("import extension") ||
        query == QStringLiteral("native extension") || query == QStringLiteral("mex"))
        return QStringLiteral("PENTA-native-extensions");
    if (query == QStringLiteral("pnx") || query == QStringLiteral(".pnx.json"))
        return QStringLiteral("PENTA-native-extension-sdk");
    return {};
}
}
