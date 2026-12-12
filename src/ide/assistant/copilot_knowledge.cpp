#include "ide/assistant/copilot_knowledge.hpp"
#include "ide/assistant/help_navigation.hpp"
#include "ide/assistant/offline_help.hpp"
#include "language/core_structure_names.hpp"
#include "language/special_structure_names.hpp"
#include <QRegularExpression>
#include <QSet>
namespace penta::assistant::copilot_knowledge {
namespace {
bool requestsConsoleInput(const QString& question){
    const auto query=question.left(256).trimmed();
    static const QRegularExpression direct(QStringLiteral(
        R"(\b(?:(?:keyboard|console|interactive|user)\s+input|input\s+(?:function|command)|prompt(?:ing)?\s+(?:the\s+user|for\s+(?:(?:a|an)\s+)?(?:value|number|input|reply|text))|wait\s+for\s+(?:(?:a|an)\s+)?(?:reply|response|input))\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression console(QStringLiteral(R"(\b(?:console|command\s+window)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression reply(QStringLiteral(R"(\b(?:enter|type|reply|respond|input|prompt)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression duringRun(QStringLiteral(R"(\b(?:running|while|during|pause|wait)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    return query.compare(QStringLiteral("input"),Qt::CaseInsensitive)==0 || direct.match(query).hasMatch() ||
        (console.match(query).hasMatch() && reply.match(query).hasMatch() && duringRun.match(query).hasMatch());
}
QStringList structureCommands(const QString& source) {
    static const QRegularExpression names(QStringLiteral(
        R"(\b(?:sequence|keyed|set_combine|(?:seq|keyed|bytes|bitset|struct|variant|enum|option|result|table|tree|trie|interval|spatial|disjoint)_[a-z_]+)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    QStringList commands;
    auto matches=names.globalMatch(source);
    while(matches.hasNext()) {
        const auto match=matches.next();
        const auto name=match.captured().toLower();
        if(name==QStringLiteral("sequence")||name==QStringLiteral("keyed")) {
            // These names are also ordinary words. Recognize explicit calls or
            // searches for the command itself, rather than an unrelated phrase.
            if(!QStringView(source).mid(match.capturedEnd()).trimmed().startsWith(QLatin1Char('('))&&
               source.trimmed().compare(name,Qt::CaseInsensitive)!=0)continue;
        }
        const auto identifier=name.toStdString();
        if((language::coreStructureBuiltin(identifier)||language::specialStructureBuiltin(identifier))&&
           !commands.contains(name))commands.append(name);
    }
    return commands;
}

QString coreProgrammingTopic(const QString& question) {
    static const QRegularExpression control(QStringLiteral(
        R"(\b(?:control flow|branching|conditional statements?|if statements?|if else|for loops?|while loops?|break statements?|continue statements?)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression functions(QStringLiteral(
        R"(\b(?:define (?:a )?function|function declarations?|function parameters?|source imports?|import (?:a )?(?:source|script|function|helper)|module namespace)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression values(QStringLiteral(
        R"(\b(?:typed variables?|variable declarations?|declare (?:a )?(?:variable|boolean|integer|string)|matrix indexing)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    if(control.match(question).hasMatch())return QStringLiteral("PENTA-core-control-flow");
    if(functions.match(question).hasMatch())return QStringLiteral("PENTA-core-functions");
    if(values.match(question).hasMatch())return QStringLiteral("PENTA-core-values");
    return {};
}

QString structureTopic(const QString& question) {
    static const QRegularExpression sequences(QStringLiteral(
        R"(\b(?:typed lists?|sequences?|priority queues?|deques?|ring buffers?|byte buffers?|bitsets?|LIFO|FIFO)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression keyed(QStringLiteral(
        R"(\b(?:dictionar(?:y|ies)|multimaps?|multisets?|sorted maps?|sorted sets?|set (?:union|intersection|difference))\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression structured(QStringLiteral(
        R"(\b(?:named structs?|tagged variants?|enums?|optional values?|result types?)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression specialized(QStringLiteral(
        R"(\b(?:table columns?|rooted trees?|disjoint sets?|union find|interval index(?:es)?|spatial index(?:es)?|prefix tr(?:ie|ies))\b)"),
        QRegularExpression::CaseInsensitiveOption);
    if(specialized.match(question).hasMatch())return QStringLiteral("PENTA-core-specialized-collections");
    if(structured.match(question).hasMatch())return QStringLiteral("PENTA-core-structured-values");
    if(keyed.match(question).hasMatch())return QStringLiteral("PENTA-core-keyed");
    if(sequences.match(question).hasMatch())return QStringLiteral("PENTA-core-sequences");
    return {};
}

QStringList objectProgrammingTopics(const QString& question, const QString& source) {
    static const QRegularExpression classes(QStringLiteral(
        R"(\b(?:OOP|object[- ]oriented(?: programming)?|(?:value|typed) class(?:es)?|class (?:definitions?|constructors?|methods?|properties)|(?:declare|define|write|create|instantiate) (?:a |an |the )?class|classes? in studio|operator overloading|operator overloads?|overload(?:ing)? (?:an? |the )?operators?)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression inheritance(QStringLiteral(
        R"(\b(?:inheritance|base class(?:es)?|derived class(?:es)?|subclass(?:es)?|abstract class(?:es)?|final (?:class(?:es)?|methods?)|virtual methods?|method overrides?|overrid(?:e|ing) (?:a )?methods?|dynamic dispatch|polymorphi(?:c|sm))\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression interfaces(QStringLiteral(
        R"(\b(?:(?:implements?|implementing|declares?|declaring|uses?|using|define|defining)\s+(?:(?:an?|two|multiple|several|more than one)\s+)?interfaces?|interface (?:methods?|contracts?)|multiple interfaces?)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression classSource(QStringLiteral(
        R"((?:^|[\n;{}])\s*(?:(?:abstract|final)\s+)?class\s+[\p{L}_])"));
    static const QRegularExpression inheritanceSource(QStringLiteral(
        R"((?:^|[\n;{}])\s*(?:abstract|final)\s+class\s|\bclass\s+[\p{L}_][\p{L}\p{N}_]*\s+extends\s|(?:^|[\n;{}])\s*(?:(?:public|protected|private)\s+)?(?:virtual|override|final)\s)"));
    static const QRegularExpression interfaceSource(QStringLiteral(
        R"((?:^|[\n;{}])\s*interface\s+[\p{L}_]|\bclass\s+[\p{L}_][\p{L}\p{N}_]*(?:\s+extends\s+[\p{L}_][\p{L}\p{N}_]*)?\s+implements\s)"));
    QStringList topics;
    const auto keyword = objectProgrammingKeyword(question.trimmed());
    if(!keyword.isEmpty())topics.append(keyword);
    if(interfaces.match(question).hasMatch() || interfaceSource.match(source).hasMatch())
        topics.append(QStringLiteral("PENTA-core-oop-interfaces"));
    if(inheritance.match(question).hasMatch() || inheritanceSource.match(source).hasMatch())
        topics.append(QStringLiteral("PENTA-core-oop-inheritance"));
    if(!topics.isEmpty() || classes.match(question).hasMatch() || classSource.match(source).hasMatch())
        topics.append(QStringLiteral("PENTA-core-oop"));
    topics.removeDuplicates();
    return topics;
}
}
QString version(){return QStringLiteral("pentarnion-local-language-0.2");}
QString coreReference(){return QStringLiteral("Pentarnion Studio uses checked .p source, explicitly ordered nonassociative algebra operations, cached native scientific callbacks and explicit execution. A native function compiles supported Pentarnion code. Import extension loads a checked manifest for an externally built Windows or Linux module. Worksheets support typed symbolic values and equations. Collections declare prototypes and return updated values. Value classes use single inheritance, explicit overrides and interface contracts. Use try/catch and typed error values for recoverable failures. Path values and the fs namespace support file and directory operations. The text and regex namespaces provide Unicode string processing and pattern matching. The serialize namespace round-trips checked data and value classes in JSON and binary archives. Foreground input(prompt) reads a real number and input(prompt, \"s\") reads literal text. Use the supplied versioned local sections for exact syntax; do not invent MATLAB syntax merely because the UI resembles MATLAB.");}
QList<CopilotReference> allReferences(){return HelpDialog::allReferences();}
CopilotReference reference(const QString& id){for(const auto& ref:allReferences())if(ref.id==id)return ref;return {};}
QList<CopilotReference> retrieve(const QString& question,const QString& context,int maximum,int characters){
    QList<CopilotReference> result;
    QSet<QString> included;
    int retained=0;
    const auto append=[&](CopilotReference ref){
        const int available=characters-retained;
        if(ref.id.isEmpty()||included.contains(ref.id)||result.size()>=maximum||available<128)return;
        const auto suffix=QStringLiteral("\n[Reference excerpt]");
        if(ref.text.size()>available)ref.text=ref.text.left(available-suffix.size())+suffix;
        retained+=ref.text.size();included.insert(ref.id);result.append(std::move(ref));
    };
    // Free-form requests often contain words that no single help page uses.
    // A documented command in the question or chosen worksheet still gives a
    // precise reference. Read the context locally before framing the request.
    static const QRegularExpression symbolicCommand(QStringLiteral(
        R"(\b(syms|symexact|symelement|symcomponents|symeq|mathdisplay|symode|symjacobian|symcode|symsolve|symresidual|symcoords|symtransform|symcompose|symmetric|symmap|symlatex|symzero|symassume|symlinsolve|symadvanced|sympoly|symstructure|symoriginal|symfrechet|symeulerlagrange|symform)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    const auto input=question.left(256)+QLatin1Char('\n')+context.left(64*1024);
    static const QRegularExpression exceptionUse(QStringLiteral(
        R"(\b(?:exception handling|runtime exceptions?|throw an error|rethrow|try[-/ ]catch|try\s*\{|catch\s*\(|throw\s+error\s*\())"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression filesystemUse(QStringLiteral(
        R"(\b(?:fs\s*\.\s*[a-z_]+|filesystem|file and folder operations|list (?:files|folders|directories)|create (?:a |the )?(?:folder|directory)|read (?:a |the )?(?:text|binary) file)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    const auto utility = coreUtilityKeyword(question.trimmed());
    if (!utility.isEmpty()) append(reference(utility));
    if (exceptionUse.match(input).hasMatch()) append(reference(QStringLiteral("PENTA-core-exceptions")));
    if (filesystemUse.match(input).hasMatch()) append(reference(QStringLiteral("PENTA-core-filesystem")));
    static const QRegularExpression textUse(QStringLiteral(
        R"(\b(?:text\s*\.\s*[a-z_]+|string processing|unicode strings?|string (?:builder|concatenation|parsing|slicing|search)|parse (?:an? )?(?:integer|number)|split (?:an? )?string)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression regexUse(QStringLiteral(
        R"(\b(?:regex\s*\.\s*[a-z_]+|regular expressions?|regex|capture groups?|tokeniz(?:er|e|ation)|lexers?)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    if (regexUse.match(input).hasMatch()) append(reference(QStringLiteral("PENTA-core-regex")));
    if (textUse.match(input).hasMatch()) append(reference(QStringLiteral("PENTA-core-text")));
    static const QRegularExpression serializationUse(QStringLiteral(
        R"(\b(?:serialize\s*\.\s*[a-z_]+|(?:de)?seriali[sz](?:ation|e|ed|ing)|versioned binary|CBOR)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression optimisationUse(QStringLiteral(
        R"(\b(?:optimi[sz]ation toolbox|constrained optimi[sz]ation|least[- ]squares fitting)\b|\b(?:minimize|lsqfit|curvefit|odefit|evolve)\s*\()"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression pdeUse(QStringLiteral(
        R"(\b(?:PDE toolbox|partial differential equations?|reaction[- ]diffusion|finite elements?)\b|\b(?:pdesolve2?|pdeflux|femsolve3?|femsystem|femtime)\s*\()"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression odeUse(QStringLiteral(
        R"(\b(?:ODE toolbox|ordinary differential equations?)\b|\b(?:odesolve|deval)\s*\()"),
        QRegularExpression::CaseInsensitiveOption);
    if (serializationUse.match(input).hasMatch()) append(reference(QStringLiteral("PENTA-core-serialization")));
    if (optimisationUse.match(question).hasMatch()) append(reference(QStringLiteral("PENTA-optimisation")));
    if (pdeUse.match(question).hasMatch()) append(reference(QStringLiteral("PENTA-pde")));
    if (odeUse.match(question).hasMatch()) append(reference(QStringLiteral("PENTA-ode")));
    static const QRegularExpression extensionIntent(QStringLiteral(
        R"(\b(?:import\s+extension|native extensions?|mex(?:-like)?|penta_native_extension(?:_query_v1)?)\b|\.pnx\.json\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression sdkIntent(QStringLiteral(
        R"(\b(?:sdk|abi|manifest|export|build|compile|dll|shared library|sha-?256)\b|\bc\+\+(?!\w))"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression cppSourceIntent(QStringLiteral(
        R"(\.(?:cpp|cc|cxx|h|hpp|hxx)\b|\bc\+\+(?!\w))"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression studioBuildIntent(QStringLiteral(
        R"(\b(?:studio|gcc|f5|f7|problems panel)\b)"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression nativeFunctionIntent(QStringLiteral(
        R"(\b(?:native\s+functions?|compiled (?:numeric |serial )?kernels?|compile (?:a )?(?:pentarnion )?(?:loop|function))\b)"),
        QRegularExpression::CaseInsensitiveOption);
    const bool cppWorkflow = cppSourceIntent.match(question).hasMatch() && studioBuildIntent.match(question).hasMatch();
    if(extensionIntent.match(input).hasMatch() || cppWorkflow) {
        append(reference(QStringLiteral("PENTA-native-extensions")));
        if(cppWorkflow || sdkIntent.match(question).hasMatch())append(reference(QStringLiteral("PENTA-native-extension-sdk")));
    }
    if(nativeFunctionIntent.match(input).hasMatch())append(reference(QStringLiteral("PENTA-native-functions")));
    static const QRegularExpression inputCall(QStringLiteral(R"(\binput\s*\()"),
        QRegularExpression::CaseInsensitiveOption);
    if(requestsConsoleInput(question)||inputCall.match(input).hasMatch())
        append(reference(QStringLiteral("PENTA-command-input")));
    static const QRegularExpression structureIntent(QStringLiteral(R"(\b(?:data structures?|typed collections?)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    auto structures=structureCommands(question.left(256));
    const auto detailedStructure=structureTopic(question);
    const auto programming=coreProgrammingTopic(question);
    const bool asksAboutStructures=!structures.isEmpty()||!detailedStructure.isEmpty()||structureIntent.match(question).hasMatch();
    const auto objectTopics=objectProgrammingTopics(question.left(256),
        asksAboutStructures||!programming.isEmpty()?QString():context.left(64*1024));
    for(const auto& topic:objectTopics)append(reference(topic));
    for(const auto& command:structureCommands(context.left(64*1024)))
        if(!structures.contains(command))structures.append(command);
    if(!structures.isEmpty() || asksAboutStructures) {
        append(reference(QStringLiteral("PENTA-core-collections")));
        for(const auto& command:structures) {
            if(result.size()>=maximum)break;
            append(reference(QStringLiteral("PENTA-command-")+command));
        }
        if(!detailedStructure.isEmpty())append(reference(detailedStructure));
    } else if(!programming.isEmpty()) {
        append(reference(programming));
    }
    static const QRegularExpression toolboxCommand(QStringLiteral(
        R"(\b(uicapabilities|uipanel|uislider|uicheckbox|uidropdown|uibutton|uion|uishow|uirun|uiclose|moviecreate|moviecapture|movieinfo|movieplay|moviepause|movieseek|figcamera|movieexport|movieclose)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression toolboxIntent(QStringLiteral(
        R"(\b(slider|scrub|AVI|MP4|movie|rotating surface|control panel|panel theme|paper theme|graphite theme|custom accent|figure typography)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    auto toolbox=toolboxCommand.globalMatch(input);
    if(toolbox.hasNext()||toolboxIntent.match(question).hasMatch()){
        // Put the shared API before broad worksheet references when context is tight.
        append(reference(QStringLiteral("PENTA-interactive-controls-animation")));
        while(toolbox.hasNext()&&result.size()<maximum){
            const auto command=toolbox.next().captured(1).toLower();
            append(reference(QStringLiteral("PENTA-command-")+command));
        }
    }
    auto commands=symbolicCommand.globalMatch(input);
    const bool symbolic=commands.hasNext()||input.contains(QStringLiteral("symbolic"),Qt::CaseInsensitive)||
        input.contains(QStringLiteral("worksheet"),Qt::CaseInsensitive);
    if(symbolic){
        const auto catalogue=allReferences();
        const auto addTopic=[&](const QString& id){
            for(const auto& ref:catalogue)if(ref.id==id){append(ref);break;}
        };
        while(commands.hasNext()&&result.size()<qMax(0,maximum-1)){
            const auto id=QStringLiteral("PENTA-command-")+commands.next().captured(1).toLower();
            if(!included.contains(id))addTopic(id);
        }
        static const QRegularExpression advancedCommand(QStringLiteral(
            R"(\b(?:symadvanced|sympoly|symstructure|symoriginal|symfrechet|symeulerlagrange|symform)\b)"),
            QRegularExpression::CaseInsensitiveOption);
        if(advancedCommand.match(input).hasMatch())addTopic(QStringLiteral("PENTA-symbolic-advanced"));
        else if(input.contains(QStringLiteral("chart"),Qt::CaseInsensitive))addTopic(QStringLiteral("PENTA-symbolic-charts"));
        else if(input.contains(QStringLiteral("symode"),Qt::CaseInsensitive)||
                input.contains(QStringLiteral("Jacobian"),Qt::CaseInsensitive))addTopic(QStringLiteral("PENTA-symbolic-odes"));
        else if(input.contains(QStringLiteral("declare"),Qt::CaseInsensitive)||
                input.contains(QStringLiteral("algebra"),Qt::CaseInsensitive))addTopic(QStringLiteral("PENTA-symbolic-declarations"));
        addTopic(QStringLiteral("PENTA-symbolic"));
    }
    if(!question.trimmed().isEmpty())
        for(const auto& match:HelpDialog::searchReferences(question,maximum))append(match.reference);
    return result;
}
QString formatReferences(const QList<CopilotReference>& references){QString result;for(const auto& ref:references)result+=QStringLiteral("\n\n[")+ref.id+QStringLiteral("] ")+ref.title+QStringLiteral(" — ")+ref.location+QStringLiteral("\n")+ref.text;return result;}
QStringList suggestedFollowups(const QString& question,const QList<CopilotReference>& references){
    for(const auto& ref:references){
        if(ref.id==QStringLiteral("PENTA-native-extensions"))return {
            QStringLiteral("Show the ordered fields manifest and its Pentarnion signatures."),
            QStringLiteral("How can I verify the deployed extension binary hash?")};
        if(ref.id==QStringLiteral("PENTA-native-functions"))return {
            QStringLiteral("Show how to compile a bounded serial loop."),
            QStringLiteral("Which operations belong in the calling script?")};
        if(ref.id==QStringLiteral("PENTA-command-input"))return {
            QStringLiteral("Show how to read a number and a text label in one script."),
            QStringLiteral("What happens if the reply is invalid or I press Ctrl+C?")};
        if(ref.id.startsWith(QStringLiteral("PENTA-core-oop")))return {
            QStringLiteral("Show a checked example of a function that accepts two different model classes."),
            QStringLiteral("How do copies of a value object behave when I update a property?")};
    }
    const auto lower=question.toLower();if(lower.contains(QStringLiteral("symbolic"))||lower.contains(QStringLiteral("worksheet"))||lower.contains(QStringLiteral("symode")))return {QStringLiteral("Explain the typed algebra declaration and multiplication grouping."),QStringLiteral("How can I verify this symbolic result in the worksheet?")};if(lower.contains(QStringLiteral("ode")))return {QStringLiteral("Explain the documented solver options for this equation."),QStringLiteral("Which native callback changes require recompilation?")};if(lower.contains(QStringLiteral("plot"))||lower.contains(QStringLiteral("figure")))return {QStringLiteral("Show a minimal documented plotting example."),QStringLiteral("Explain the difference between figure and subplot layouts.")};return {QStringLiteral("Which local specification supports this syntax?"),QStringLiteral("Explain the multiplication grouping in the supplied expression.")};}
}
