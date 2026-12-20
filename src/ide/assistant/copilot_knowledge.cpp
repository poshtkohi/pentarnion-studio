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

QString interpolationTopic(const QString& source) {
    static const QRegularExpression algebra(QStringLiteral(
        R"(\b(?:(?:algebra|pentarnion|quaternion|octonion|Clifford|complex)[- ]valued (?:interpolation|samples?)|interpolat\w* (?:an? )?(?:algebra|pentarnion|quaternion|octonion|Clifford|complex)(?:s| (?:elements?|values?|samples?))?)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression scattered(QStringLiteral(
        R"(\b(?:scatteredinterp|scattered (?:data|observations?|samples?|points?|interpolation)|irregular(?:ly spaced)? (?:data|samples?|sites?)|Delaunay interpolation|inverse[- ]distance (?:weighting|interpolation)|radial[- ]basis (?:function|functions|interpolation|approximation|fitting)|IDW|RBF)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression grids(QStringLiteral(
        R"(\b(?:interp(?:2|3|nd)|gridded interpolation|regular grids?|rectangular grids?|Cartesian grids?|multidimensional interpolation|(?:multi|bi|tri)linear interpolation|grid interpolation)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression curves(QStringLiteral(
        R"(\b(?:interp1|spline|splines|not[- ]a[- ]knot|periodic cubic|PCHIP|Akima|makima|one[- ]dimensional interpolation|shape[- ]preserving interpolation|piecewise linear interpolation)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    if(algebra.match(source).hasMatch())return QStringLiteral("PENTA-interpolation-algebra");
    if(scattered.match(source).hasMatch())return QStringLiteral("PENTA-interpolation-scattered");
    if(grids.match(source).hasMatch())return QStringLiteral("PENTA-interpolation-grids");
    if(curves.match(source).hasMatch())return QStringLiteral("PENTA-interpolation-one-dimensional");
    return {};
}

void interpolationContext(const QString& question, const QString& source,
                          const auto& append) {
    static const QRegularExpression intent(QStringLiteral(
        R"(\b(?:interpolat(?:e|es|ed|ing|ion)|interpolants?|interpolation and approximation)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression exact(QStringLiteral("^(?:interp1|interp2|interp3|interpnd|scatteredinterp)$"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression call(QStringLiteral(R"(\b(interp1|interp2|interp3|interpnd|scatteredinterp)\s*\()"),
        QRegularExpression::CaseInsensitiveOption);
    const auto topic=interpolationTopic(question);
    auto calls=call.globalMatch(source);
    const bool exactQuery=exact.match(question.trimmed()).hasMatch();
    if(!exactQuery&&!calls.hasNext()&&topic.isEmpty()&&!intent.match(question).hasMatch())
        return;

    append(reference(QStringLiteral("PENTA-interpolation")));
    if(exactQuery) {
        append(reference(QStringLiteral("PENTA-command-")+question.trimmed().toLower()));
    } else if(!topic.isEmpty()) {
        append(reference(topic));
    }
    QSet<QString> seenCommands;
    while(calls.hasNext()&&seenCommands.size()<5) {
        const auto command=calls.next().captured(1).toLower();
        if(seenCommands.contains(command))continue;
        seenCommands.insert(command);
        append(reference(QStringLiteral("PENTA-command-")+command));
        if(topic.isEmpty())append(reference(interpolationTopic(command)));
    }
    if(!topic.isEmpty())append(reference(topic));
}

// Keep general questions about ODE integration and files with their own
// toolboxes. A named project or command identifies a multiphysics study.
QString multiphysicsStudyTopic(const QString& text) {
    constexpr auto insensitive=QRegularExpression::CaseInsensitiveOption;
    // Route specific mode names before a generic command or the Model Builder.
    static const std::pair<QRegularExpression,QString> cells[]={
        {QRegularExpression(QStringLiteral(R"mp(\b(?:PatchKinetics|ChannelKinetics|custom channel kinetics|native channel (?:model|kinetics)|cell_host\.hpp|mp_cellular)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-cell-host")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:cell[- ]osmotic[- ]swelling|osmotic[- ](?:transport|swelling|shrinkage|water)|stretch[- ]gat\w*|mechanosensitive)\b|mpcell\s*\([^\n]*"swelling")mp"),insensitive),
         QStringLiteral("PENTA-mp-cell-swelling")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:ion[- ]double[- ]layer|ion[- ]electroosmosis|double[- _]layer|Poisson[-– ]Nernst[-– ]Planck|electroosmo\w*|resolved PNP|mpions[^?\n]*pnp)\b|mpcell\s*\([^\n]*"resolved")mp"),insensitive),
         QStringLiteral("PENTA-mp-pnp")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:cell[- ]branched[- ]kinetics|cell[- ]electrodiffusion|extracellular electrodiffusion|membrane_voltage|3D cellular electrophysiology|electroneutral compartments?)\b|mpcell\s*\([^\n]*"(?:branched|coupled)")mp"),insensitive),
         QStringLiteral("PENTA-mp-cell-electric")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:membrane[- ](?:action[- ]potential|markov)|Hodgkin[-– _]Huxley|Markov[- ](?:state[- ])?(?:membrane[- ])?channel|mpmembrane[^?\n]*markov)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-channels")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:ion[- ](?:equilibrium|membrane[- ]diffusion)|mpions|Nernst (?:voltage|potential|equilibrium)|Butler[-– ]Volmer|electrode reactions?)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-ions")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:mpmembrane|membrane[- ](?:passive|voltage[- ]clamp|capacitance|charging)|passive membrane|voltage[- ]clamp(?![- ]membrane)|current clamp)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-patches")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:mpcell|cell[- ]nuclear[- ]calcium|nuclear calcium|calcium diffusion|calcium exchange)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-compartments")}
    };
    for(const auto& [pattern,id]:cells) if(pattern.match(text).hasMatch()) return id;
    // Scope short terms such as "source" or "compare" to the interactive
    // model tree. Project names are also valid questions on their own.
    static const QRegularExpression builderIntent(QStringLiteral(
        R"mp(\b(?:model[- ]builder|(?:compact|geometry|model)[- ]tree|transformation[- ]history|pmp|gizmo|(?:save|open|revert|load) (?:a |the )?(?:multiphysics )?model|(?:delete|remove) (?:a |the )?(?:model step|geometry object)|live[- ](?:geometry|cad)|geometry[- ](?:tab|viewport|preview)|builder[- ](?:move|rotate|scale|sphere|window|assembly|heated[- ]plate|perforated[- ]plate|conducting[- ]block|layered[- ]wall|transient[- ]heat|load[- ]sweep|channel[- ]flow|pulse|solid[- ]beam|joule[- ]heating|slice|weak[- ]equation))\b)mp"),insensitive);
    if(builderIntent.match(text).hasMatch()){
        static const std::pair<QRegularExpression,QString> builderTopics[]={
            {QRegularExpression(QStringLiteral(R"mp(\b(?:pmp|sav(?:e|ed|ing)|reopen|revert to saved|(?:open|load) (?:a |the )?(?:multiphysics )?model)\b)mp"),insensitive),
             QStringLiteral("PENTA-mp-builder-file")},
            {QRegularExpression(QStringLiteral(R"mp(\b(?:gizmo|(?:compact|geometry|model)[- ]tree|dimensions?|position\w*|torus|translat\w*|transform\w*|drag\w*|rotat\w*|scal(?:e|ing)|move|moving|snap\w*|undo|redo|delete|remove|right[- ]click)\b)mp"),insensitive),
             QStringLiteral("PENTA-mp-builder-gizmo")},
            {QRegularExpression(QStringLiteral(R"mp(\b(?:live[- ](?:geometry|cad)|geometry[- ](?:tab|viewport|preview)|viewport|through selected step|preview|isolate|material colou?rs?|builder[- ](?:sphere|window|assembly))\b)mp"),insensitive),
             QStringLiteral("PENTA-mp-builder-geometry")},
            {QRegularExpression(QStringLiteral(R"mp(\b(?:source|editor|import|declarative|round[- ]trip|builder[- ]weak[- ]equation)\b|\.p\b)mp"),insensitive),
             QStringLiteral("PENTA-mp-builder-source")},
            {QRegularExpression(QStringLiteral(R"mp(\b(?:compar\w*|results?|reports?|animat\w*|frames?|export|PNG|HTML|builder[- ](?:transient[- ]heat|load[- ]sweep|channel[- ]flow|pulse))\b)mp"),insensitive),
             QStringLiteral("PENTA-mp-builder-results")},
            {QRegularExpression(QStringLiteral(R"mp(\b(?:pick\w*|selections?|mesh\w*|refin\w*|geometry|builder[- ](?:perforated[- ]plate|slice))\b)mp"),insensitive),
             QStringLiteral("PENTA-mp-builder-mesh")},
            {QRegularExpression(QStringLiteral(R"mp(\b(?:physics|materials?|boundar(?:y|ies)|loads?|stud(?:y|ies)|builder[- ](?:conducting[- ]block|layered[- ]wall|solid[- ]beam|joule[- ]heating))\b)mp"),insensitive),
             QStringLiteral("PENTA-mp-builder-physics")}
        };
        for(const auto& [match,lesson]:builderTopics)
            if(match.match(text).hasMatch())return lesson;
        return QStringLiteral("PENTA-mp-builder");
    }
    // The CAD and fluid galleries both contain a microfluidic mixer.
    static const QRegularExpression mixer(QStringLiteral(R"(\bmicrofluidic[- ]mixers?\b)"),insensitive);
    static const QRegularExpression mixerGeometry(QStringLiteral(
        R"(\b(?:CAD|cadmesh|geometry|mesh(?:es|ing)?|triangulation|Gmsh)\b)"),insensitive);
    if(mixer.match(text).hasMatch()&&!mixerGeometry.match(text).hasMatch())
        return QStringLiteral("PENTA-mp-flow-transport");
    // Resolve a specific weak operator before more general thermal or surface topics.
    static const std::pair<QRegularExpression,QString> weakTopics[]={
        {QRegularExpression(QStringLiteral(R"mp(\b(?:mpverify|mporder|manufactured[- ]convergence|weak (?:study|form) sensitivity)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-weak-verify")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:mpweakproduct|quaternion[- ]weak[- ]reaction|ordered weak product)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-weak-product")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:load continuation|nonlinear[- ]continuation|mpweaksolve[^?\n]*continuation)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-weak-continuation")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:mpweaksolve|matrix[- ]free (?:diffusion|Newton)|newton_krylov|Krylov weak solver)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-weak-solvers")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:mplaw|tabulated[- ]conductivity|anisotropic[- ]conduction|weak material law)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-weak-materials")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:mplink|nonmatching[- ](?:heat|meshes)|nonlocal[- ]feedback|conservative weak transfer)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-weak-links")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:membrane[- ]DAE|membrane differential[-– ]algebraic|algebraic bulk potentials)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-weak-dae")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:bulk (?:and|to) surface weak forms?|bulk[- ]surface[- ]diffusion|surface weak form)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-weak-surface")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:global[- ](?:mean|integral)[- ]constraint|prescribed mean|Lagrange multiplier for a mean)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-global")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:mpweak|mpunknown|mpessential|weak[- ](?:PDEs?|Poisson|residuals?))\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-weak")}
    };
    for(const auto& [match,lesson]:weakTopics)
        if(match.match(text).hasMatch())return lesson;
    // Resolve coupled-flow tasks before the overlapping heat, solid and pressure topics.
    static const std::pair<QRegularExpression,QString> flowTopics[]={
        {QRegularExpression(QStringLiteral(R"mp(\b(?:animate (?:a )?(?:moving|deforming)|interface work|quality_history|energy_history|motion checkpoint|moving particle paths)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-motion-results")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:mpfsibenchmark|Turek[-– ]Hron|FSI[12])\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-benchmark")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:mpmovingtransport|moving[- ](?:domain|surface|transport)|deforming[- ]cell[- ]transport|surface[- ]dilution)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-moving-transport")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:membrane frequenc(?:y|ies)|elastic[- ]membrane|modal[- ](?:studies|study|analysis|frequencies)|harmonic[- ](?:analysis|response)|vibration modes)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-vibration")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:mpdynamics|structural dynamics|viscoelastic[- ]relaxation|spectral_radius|Newmark|generalized[- ]alpha|generalised[- ]alpha|vibrating[- ]cantilever)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-dynamics")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:mpfsi|two[- ]way[- ](?:fluid|coupling)|fluid[-– ]structure interaction|Aitken|compliant[- ]microchannel|pulsatile[- ]elastic[- ]tube|FSI)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-fsi")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:mpale|moving_wall|oscillating[- ]cylinder|ALE|arbitrary Lagrangian)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-ale")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:mpmotion|moving[- ]meshes|moving[- ]mesh|geometric conservation|deforming[- ]mesh|moving[- ]piston)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-moving-mesh")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:fluid[_ -]load(?:s)?|flow[- ]induced|fluid[-– ]structure|fluid[- ](?:force|traction|pressure load)|FSI)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-flow-solid")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:buoyancy|Boussinesq|natural[- ]convection|convective[- ]cooling|heated[- ]microchannel|fluid[- ]heat|forced[- ]convection)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-flow-heat")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:fluid[_ -]transport|algebra[_ -]transport|electric[_ -]force|perfusion|reactive wall|tracer[- ](?:flow|advection)|fluid[- ](?:species|transport)|coupled (?:flow|transport) and (?:transport|flow))\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-flow-transport")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:mpstreamline|streamlines?|streamtubes?|pathlines?|particle[- ](?:paths?|traces?)|vorticity|mppathline)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-flow-paths")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:mpframe|switch_times|pulsatile[- ]flow|(?:transient|unsteady)[- ](?:fluid|flow|Navier[-–— ]Stokes|laminar)|vortex[- ]shedding|time[- ]dependent (?:inlet|flow))\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-flow-time")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:mpflowrate|flow[- ]around[- ](?:a[- ])?cylinder|drag (?:and lift|coefficient|force)|lift coefficient|flow[- ]rates?|wall[_ -]shear(?:[_ -]stress)?|DFG[- ]benchmark)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-flow-force")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:viscosity|non[- ]?Newtonian|Carreau(?:[- ]Yasuda)?|Bingham|shear[_ -]rate|shear[- ]thinning|dynamic[_ -]viscosity|rheology)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-flow-materials")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:velocity[- ]inlet|pressure[- ](?:inlet|outlet)|fluid[- ](?:inlet|wall|boundar(?:y|ies))|Couette(?:[- ]flow)?|moving[- ]wall|no[_ -]slip|normal[_ -]pressure|flow_rate|inlet[- ]profile)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-flow-bc")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:laminar[_ -]flow|Navier[-–— ]Stokes|lid[- ]driven[- ]cavity|Reynolds[- ]number|inertial flow)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-flow-laminar")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:creeping[_ -]flow|Stokes flow|plane[- ]Poiseuille(?:[- ]flow)?|circular[- ]pipe[- ]flow|flow[- ]around[- ](?:a[- ])?sphere|fluid[_ -]dynamics|incompressible flow|Taylor[- ]Hood|CFD|Stokes|Poiseuille)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-flow")}
    };
    for(const auto& [match,lesson]:flowTopics)
        if(match.match(text).hasMatch())return lesson;
    // Match the specific mechanical task before generic field-order and heat terms.
    static const std::pair<QRegularExpression,QString> solidTopics[]={
        {QRegularExpression(QStringLiteral(R"mp(\b(?:animat\w* (?:an? )?(?:solid|deformation|displacement)|(?:deformation|displacement|solid)[- ](?:movie|animation)|moviecapture[^?]*deformation_scale|deformation_scale[^?]*moviecapture)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-solid-movie")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:mpenergy|I[12]bar|(?:custom|user[- ]defined)[- ](?:strain[- ])?energy|stored[- ]energy[- ](?:law|function))\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-energy")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:chemical[_ -]swelling|swelling coefficient|concentration[- ]induced (?:deformation|strain|expansion))\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-solid-swelling")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:thermal[_ -]expansion|electrothermal[- ]actuator|bimetallic[- ]strip|thermoelastic(?:ity)?|thermomechanics|mpcoupling)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-solid-thermal")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:nearly[- ]incompressible|incompressible[- ]solid|mixed[- ](?:pressure|displacement)|volumetric[- ]locking|pressure[_ -](?:gauges|dofs)|formulation\s*=\s*["']mixed)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-solid-mixed")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:orthotrop(?:ic|y)|anisotropic (?:elasticity|stiffness)|composite[- ]elastic[- ]block|elastic (?:moduli|constants)|stiffness matrix for (?:a )?solid)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-solid-materials")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:neo[_ -]?hookean|saint[_ -]venant[_ -]kirchhoff|mooney[_ -]rivlin|yeoh|ogden|hyperelastic(?:ity)?|finite[- ]strain|load_steps)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-hyperelastic")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:mpslice|von[_ -]mises|principal[_ -](?:stress|strain)(?:_[123])?|stress concentration|hydrostatic[_ -]pressure|deformation[_ -]scale|(?:stress|strain)_(?:xx|yy|zz|xy|yz|xz)|strain_energy_density|volume_ratio|show_original)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-solid-results")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:mpforce|body[_ -]force|support[- ]reactions?|pressuri[sz]ed[- ](?:cylinder|spherical[- ]shell)|applied[_ -]force|reaction[_ -](?:force|moment)|traction|roller[- ](?:boundary|support)|prescribed displacement|pressure load)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-solid-loads")},
        {QRegularExpression(QStringLiteral(R"mp(\b(?:solid[_ -]mechanics|plane[_ -](?:stress|strain)|linear[_ -]elastic(?:ity)?|cantilever(?:[- ]beam)?|elastic (?:beam|solid)|perforated[- ]plate[- ]stress|deformable[- ]cell(?:[- ]with[- ]nucleus)?|young[_ -]modulus|poisson[_ -]ratio)\b)mp"),insensitive),
         QStringLiteral("PENTA-mp-solid")}
    };
    for(const auto& [match,lesson]:solidTopics)
        if(match.match(text).hasMatch())return lesson;
    static const QRegularExpression restart(QStringLiteral(
        R"(\b(?:mp(?:save|load|resume)|mpstate|simulation[- ]restart)\b)"),insensitive);
    static const QRegularExpression sweep(QStringLiteral(
        R"(\b(?:mpsweep|conductivity[- ]sweep|multiphysics parameter sweep)\b)"),insensitive);
    static const QRegularExpression events(QStringLiteral(
        R"(\b(?:mpevent|pulsed[- ]joule[- ]heating|threshold[- ]controlled[- ]heater|voltage[- ]clamp[- ]membrane)\b)"),insensitive);
    static const QRegularExpression sequence(QStringLiteral(
        R"(\b(?:stationary[- ]to[- ]transient|(?:start|initiali[sz]e) (?:a )?transient (?:study )?from (?:an? )?(?:equilibrium|stationary|steady))\b)"),insensitive);
    static const QRegularExpression initial(QStringLiteral(
        R"(\bconsistent[- ]electrothermal[- ]start\b)"),insensitive);
    static const QRegularExpression steps(QStringLiteral(
        R"(\bstiff[- ]reaction[- ]diffusion\b)"),insensitive);
    static const QRegularExpression adaptive(QStringLiteral(
        R"(\b(?:adaptive[- ]heat[- ]transfer|multiscale[- ]cell)\b)"),insensitive);
    // A specific approximation setting takes priority over generic solver and
    // physics names elsewhere in the same script. Keep plain "order" and
    // "quadrature" scoped to multiphysics so standalone FEM remains separate.
    static const QRegularExpression goal(QStringLiteral(
        R"mesh(\b(?:goal_indicators|goal[- ](?:oriented|estimates?|indicators?)|dual[- ]weighted residuals?)\b|\bindicator\s*=\s*"goal")mesh"),insensitive);
    static const QRegularExpression remesh(QStringLiteral(
        R"(\b(?:adapt_times|adapt_fraction|adapt_history|refine during a transient|dynamic mesh refinement|transient remeshing)\b)"),insensitive);
    static const QRegularExpression hp(QStringLiteral(
        R"mesh(\b(?:hp_history|hp[- ](?:adapt\w*|refin\w*|study)|quadratic[- ]convergence|element_orders)\b|\brefinement\s*=\s*"hp")mesh"),insensitive);
    static const QRegularExpression mixed(QStringLiteral(
        R"(\b(?:mixed[- ]orders?|field_orders)\b)"),insensitive);
    static const QRegularExpression curved(QStringLiteral(
        R"(\b(?:geometry_order|curved[- ](?:cylinders?|spherical[- ]shell|nuclear[- ]transport|branched[- ]cell|geometr\w*|interfaces?))\b)"),insensitive);
    static const QRegularExpression quadratic(QStringLiteral(
        R"(\bquadratic[- ](?:heat[- ]transfer|capacitor|quaternion[- ]diffusion)\b)"),insensitive);
    static const QRegularExpression orderContext(QStringLiteral(
        R"(\b(?:mpstudy|mpsolve|mpconvergence|multi[- ]?physics)\b)"),insensitive);
    static const QRegularExpression perField(QStringLiteral(R"(\borders\s*=\s*\[)"),insensitive);
    static const QRegularExpression degree(QStringLiteral(R"(\b(?:order\s*=\s*[12]|P[12]|quadratic)\b)"),insensitive);
    static const QRegularExpression integration(QStringLiteral(R"(\bquadratic[- ]joule[- ]heating\b)"),insensitive);
    if(goal.match(text).hasMatch())return QStringLiteral("PENTA-mp-goal");
    if(remesh.match(text).hasMatch())return QStringLiteral("PENTA-mp-remesh");
    if(hp.match(text).hasMatch())return QStringLiteral("PENTA-mp-hp");
    const bool inStudy=orderContext.match(text).hasMatch();
    if(mixed.match(text).hasMatch()||(inStudy&&perField.match(text).hasMatch()))return QStringLiteral("PENTA-mp-mixed");
    if(integration.match(text).hasMatch()||(inStudy&&text.contains(QStringLiteral("quadrature"),Qt::CaseInsensitive)))
        return QStringLiteral("PENTA-mp-quadrature");
    if(curved.match(text).hasMatch())return QStringLiteral("PENTA-mp-curved");
    if(quadratic.match(text).hasMatch()||(inStudy&&degree.match(text).hasMatch()))return QStringLiteral("PENTA-mp-orders");
    static const QRegularExpression spatial(QStringLiteral(
        R"mesh(\b(?:mpconvergence|mesh[- ](?:convergence|independence)|spatial[- ]convergence|spatial_(?:history|converged|status|levels|quantity|field|[ar]tol)|rate_valid|adaptive[- ]spherical[- ]shell|l-shaped[- ]domain)\b|\bquantity\s*=\s*"convergence")mesh"),insensitive);
    static const QRegularExpression refine(QStringLiteral(
        R"mesh(\b(?:adaptive[- ]mesh(?:es)?|spatial[- ]refinement|spatial_adaptive|spatial_error|max_refinements|mark_fraction|adaptive[- ](?:perforated[- ]plate|branched[- ]cell|capacitor))\b|\brefinement\s*=\s*"adaptive")mesh"),insensitive);
    static const QRegularExpression indicator(QStringLiteral(
        R"mesh(\b(?:indicator_fields|marking_scores|(?:jump|residual|recovery)_indicators|(?:mesh|flux[- ]jump|recovery|spatial)[- ]indicators?|adaptive[- ](?:joule[- ]heating|quaternion[- ]diffusion)|multilayer[- ]interface[- ]refinement)\b|\bindicator\s*=\s*"(?:jump|recovery|residual|combined)")mesh"),insensitive);
    static const QRegularExpression replay(QStringLiteral(
        R"(\b(?:adaptive[- ](?:reaction[- ]diffusion|nuclear[- ]transport)|field_(?:changes|rms|[ar]tol))\b)"),insensitive);
    static const QRegularExpression transient(QStringLiteral(R"(\b(?:transient|bdf|end_time|time[- ]dependent)\b)"),insensitive);
    if(indicator.match(text).hasMatch())return QStringLiteral("PENTA-mp-indicators");
    const bool local=refine.match(text).hasMatch(), mesh=spatial.match(text).hasMatch();
    if(((local||mesh)&&transient.match(text).hasMatch())||(!local&&replay.match(text).hasMatch()))
        return QStringLiteral("PENTA-mp-replay");
    if(local)return QStringLiteral("PENTA-mp-refinement");
    if(mesh)return QStringLiteral("PENTA-mp-spatial");
    if(restart.match(text).hasMatch())return QStringLiteral("PENTA-mp-restart");
    if(sweep.match(text).hasMatch())return QStringLiteral("PENTA-mp-sweep");
    if(events.match(text).hasMatch())return QStringLiteral("PENTA-mp-events");
    if(sequence.match(text).hasMatch())return QStringLiteral("PENTA-mp-sequence");
    if(initial.match(text).hasMatch())return QStringLiteral("PENTA-mp-initialisation");
    if(steps.match(text).hasMatch())return QStringLiteral("PENTA-mp-diagnostics");
    if(adaptive.match(text).hasMatch())return QStringLiteral("PENTA-mp-adaptive");

    static const QRegularExpression study(QStringLiteral(
        R"(\b(?:multi[- ]?physics|mp(?:study|plot|solve|physics|model|result|parameter)|transient stud(?:y|ies)|electrothermal)\b)"),insensitive);
    if(!study.match(text).hasMatch())return {};
    static const QRegularExpression checkpoint(QStringLiteral(
        R"(\b(?:checkpoints?|resum(?:e|ing)|restart(?:ing)?)\b)"),insensitive);
    static const QRegularExpression parameters(QStringLiteral(
        R"(\b(?:sweeps?|sweeping|continuation|max_bisections)\b)"),insensitive);
    static const QRegularExpression switchLoad(QStringLiteral(
        R"(\b(?:events?|event_times|event_indices|thresholds?|pulse train|switch(?:es|ing)?)\b)"),insensitive);
    static const QRegularExpression equilibrium(QStringLiteral(
        R"(\b(?:initial_solution|from (?:an? )?(?:equilibrium|steady state|stationary solution))\b)"),insensitive);
    static const QRegularExpression consistent(QStringLiteral(
        R"(\b(?:max_ic_iterations|consistent initial\w*|initial algebraic|initiali[sz]\w* (?:the )?algebraic)\b)"),insensitive);
    static const QRegularExpression diagnostics(QStringLiteral(
        R"diag(\b(?:(?:step_times|timesteps|rejected_steps|iterations_per_step|diagnostics|(?:accepted|rejected|internal) (?:time )?steps?|error estimates?)\b|quantity\s*=\s*"(?:timestep|iterations|order|error)"))diag"),insensitive);
    static const QRegularExpression bdf(QStringLiteral(
        R"(\b(?:bdf|idas|adaptive|[ar]tol|output_times|output times?|(?:initial|min|max)_step)\b)"),insensitive);
    if(checkpoint.match(text).hasMatch())return QStringLiteral("PENTA-mp-restart");
    if(parameters.match(text).hasMatch())return QStringLiteral("PENTA-mp-sweep");
    if(switchLoad.match(text).hasMatch())return QStringLiteral("PENTA-mp-events");
    if(equilibrium.match(text).hasMatch())return QStringLiteral("PENTA-mp-sequence");
    if(consistent.match(text).hasMatch())return QStringLiteral("PENTA-mp-initialisation");
    if(diagnostics.match(text).hasMatch())return QStringLiteral("PENTA-mp-diagnostics");
    if(bdf.match(text).hasMatch())return QStringLiteral("PENTA-mp-adaptive");
    return {};
}

QString multiphysicsTopic(const QString& question) {
    const auto studyTopic=multiphysicsStudyTopic(question);
    if(!studyTopic.isEmpty())return studyTopic;
    static const QRegularExpression algebra(QStringLiteral(
        R"(\b(?:(?:algebra|quaternion|algebra[- ]valued|vector)[- ](?:sub)?domains?|(?:quaternion|algebra)[- ](?:interface|transfer)|(?:quaternion|algebra)[^?\n]{0,32}(?:interface|region|multiphysics|subdomain)|(?:subdomain|multiphysics|interface)[^?\n]{0,32}(?:quaternion|algebra))\b)"),QRegularExpression::CaseInsensitiveOption);
    if(algebra.match(question).hasMatch())return QStringLiteral("PENTA-mp-algebra");
    static const QRegularExpression forms(QStringLiteral(
        R"(\b(?:(?:coefficient|general)[_ -]form[_ -](?:pdes?|equations?)|general[- ]and[- ]coefficient[- ]pde)\b)"),QRegularExpression::CaseInsensitiveOption);
    if(forms.match(question).hasMatch())return QStringLiteral("PENTA-mp-forms");
    static const QRegularExpression gating(QStringLiteral(
        R"(\b(?:membrane_transport|voltage[- ]gated[- ]membranes?|(?:couple|control) current (?:with|to) a gate|membrane (?:transport|conductance|voltage))\b)"),QRegularExpression::CaseInsensitiveOption);
    if(gating.match(question).hasMatch())return QStringLiteral("PENTA-mp-gating");
    static const QRegularExpression chemistry(QStringLiteral(
        R"(\b(?:mpreaction|stoichiometr(?:y|ic)|chemical_reaction|reactive[- ]chamber|chemical reaction(?:s| engineering)?)\b)"),QRegularExpression::CaseInsensitiveOption);
    if(chemistry.match(question).hasMatch())return QStringLiteral("PENTA-mp-chemistry");
    static const QRegularExpression species(QStringLiteral(
        R"(\b(?:transport_diluted_species|(?:transport of )?dilut(?:e|ed) species|electric(?:al)? drift|microfluidic[- ]transport|species transport|ionic mobility)\b)"),QRegularExpression::CaseInsensitiveOption);
    if(species.match(question).hasMatch())return QStringLiteral("PENTA-mp-species");
    static const QRegularExpression contactPower(QStringLiteral(
        R"(\b(?:joule[_ -](?:power|bulk|contact)|(?:contact|interfacial|joint) (?:heat(?:ing)?|loss(?:es)?|dissipation|power)|resistive[- ]contacts?|joule[- ]busbar|electrical busbar)\b)"),QRegularExpression::CaseInsensitiveOption);
    if(contactPower.match(question).hasMatch())return QStringLiteral("PENTA-mp-contact-power");
    static const QRegularExpression capacitor(QStringLiteral(
        R"(\b(?:electrostatics?|(?:parallel[- ]?)?plate[- ]capacitor|absolute permittivity|electric displacement|charge_density)\b)"),QRegularExpression::CaseInsensitiveOption);
    if(capacitor.match(question).hasMatch())return QStringLiteral("PENTA-mp-capacitor");
    static const QRegularExpression physics(QStringLiteral(
        R"(\b(?:mpphysics|physics interfaces?|heat_transfer|electric_currents|composite[- ]heat[- ]transfer)\b)"),QRegularExpression::CaseInsensitiveOption);
    if(physics.match(question).hasMatch())return QStringLiteral("PENTA-mp-physics");
    static const QRegularExpression probes(QStringLiteral(
        R"(\b(?:mp(?:average|integrate|jump|trace|probe|flux|balance)|interface (?:traces?|jumps?)|field (?:averages?|probes?)|(?:probe|sample) (?:a |the )?(?:volume|domain|surface) field|outward (?:integrated )?flux)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression kinetics(QStringLiteral(
        R"(\b(?:mpkinetics|distributed (?:ODEs?|DAEs?|kinetics)|(?:local|interface|membrane|surface) kinetics|catalytic[- ]interface|(?:local|distributed) algebraic constraints?)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression loads(QStringLiteral(
        R"(\b(?:mpparameter|(?:time[- ]dependent|dynamic|varying) (?:boundary (?:condition|value|load)s?|Robin (?:conditions?|loads?)|heat flux)|(?:temperature|voltage) ramp)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression internal(QStringLiteral(
        R"(\b(?:internal (?:membranes?|surface fields?)|interface (?:storage|fields?|equations?)|membrane storage|core[-– ]shell particle|nuclear (?:membrane|envelope)|(?:transport|diffusion|exchange) (?:in|through|across) (?:a |the )?(?:branched cell|organelles?|cell with (?:a )?nucleus))\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression transfers(QStringLiteral(
        R"(\b(?:mptransfer|two[- ]sided (?:interfaces?|flux|transfer|coupling)|(?:selective|permeable|semipermeable)[- ]membranes?|(?:transfer|flux) across (?:a |an |the )?(?:interface|(?:internal )?joint)|multilayer[- ]conductor|interfac(?:e|ial) transfer)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression domains(QStringLiteral(
        R"(\b(?:multi[- ]?domain|subdomain (?:fields?|equations?)|domain stud(?:y|ies)|restricted (?:region |volume |scalar )?fields?|restrict (?:a |the )?field|separate (?:domains|fields)|two[- ]compartment[- ]diffusion|composite[- ]thermal[- ]sphere)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression exchange(QStringLiteral(
        R"(\b(?:mpexchange|membrane[- ]exchange|(?:(?:bulk|volume)[-– ](?:and[- ]|to[- ])?surface|surface[-– ](?:bulk|volume)) (?:exchange|transfer|coupling)|exchange (?:flux|between (?:the )?bulk and (?:the )?surface)|balance_history)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression surface(QStringLiteral(
        R"(\b(?:surface[- ]diffusion|tangential diffusion|local surface ODEs?|surface (?:concentrations?|equations?)|boundary fields?)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression reaction(QStringLiteral(
        R"(\b(?:transient[- ]reaction|time[- ]dependent reaction|(?:BDF2|backward Euler) (?:steps?|integration|frames?) (?:in|for) (?:mpstudy|multiphysics)|transient (?:results?|frames?|snapshots?))\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression transient(QStringLiteral(
        R"(\b(?:transient[- ](?:heat|conduction|stud(?:y|ies)|multiphysics)|time[- ]dependent heat|(?:volumetric |specific )?heat capacity|thermal storage)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression feedback(QStringLiteral(
        R"(\b(?:electro[- ]?thermal(?:[- ]feedback)?|temperature[_ -]feedback|temperature[- ]dependent[- ](?:resistors?|(?:electrical )?conductivity)|(?:fully[_ -]coupled|segregated) (?:stud(?:y|ies)|solves?|solvers?|fields?|coupling)|coupling (?:methods?|modes?|strategies))\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression joule(QStringLiteral(
        R"(\b(?:mpcouple|joule_heating|(?:non[- ]?uniform|spatial|local|one[- ]way)[- ]Joule(?:[- ]heating)?|Joule (?:losses|dissipation)|(?:transfer|couple|automatic) (?:the )?Joule heating)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression reactions(QStringLiteral(
        R"(\b(?:coupled[- ]reaction[- ](?:and )?diffusion|reacting fields|coupled stationary equations?)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression equations(QStringLiteral(
        R"(\b(?:mpequation|non[- ]?linear[- ]diffusion|(?:custom|user[- ]defined) stationary equations?|(?:source|flux|diffusion) expressions?|field[- ]dependent (?:sources?|diffusion))\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression slab(QStringLiteral(
        R"(\b(?:mpinterface|(?:multi[- ]?layer(?:ed)?|layered|two[- ]layer)[- ]slabs?|thermal[- ]contact|contact (?:resistance|conductance)|temperature jump|interface continuity)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression results(QStringLiteral(
        R"(\b(?:mp(?:plot|study|solve|result)|(?:flux|current|heat|power) balance|(?:cell|integrated) sources?|(?:plot|inspect|check) (?:the )?(?:temperature|potential|cell flux|terminal reactions)|stationary stud(?:y|ies))\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression electric(QStringLiteral(
        R"(\b(?:conducting[- ]blocks?|electric(?:al)? (?:potential|conduction|conductivity|current)|current densit(?:y|ies)|voltage drop|Joule heating)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression heat(QStringLiteral(
        R"(\b(?:mpboundary|heat (?:conduction|flux|transfer)|thermal (?:conduction|conductivity)|(?:stationary|steady[- ]state) heat|fixed temperature|convective cooling|insulated (?:boundar(?:y|ies)|faces?))\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression materials(QStringLiteral(
        R"(\b(?:mp(?:material|property|field|convert)|(?:assign|define|add) (?:an? )?materials?|material (?:properties|assignments?)|typed fields?|algebra[- ]valued fields?|conductivity tensor)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression components(QStringLiteral(
        R"(\b(?:mp(?:model|component|select|indices)|named (?:regions?|boundar(?:y|ies)|selections?|interfaces?)|(?:region|boundary|interface|mesh) selections?)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    if(probes.match(question).hasMatch())return QStringLiteral("PENTA-mp-probes");
    if(kinetics.match(question).hasMatch())return QStringLiteral("PENTA-mp-kinetics");
    if(loads.match(question).hasMatch())return QStringLiteral("PENTA-mp-loads");
    if(internal.match(question).hasMatch())return QStringLiteral("PENTA-mp-internal");
    if(transfers.match(question).hasMatch())return QStringLiteral("PENTA-mp-transfers");
    if(domains.match(question).hasMatch())return QStringLiteral("PENTA-mp-domains");
    if(exchange.match(question).hasMatch())return QStringLiteral("PENTA-mp-exchange");
    if(surface.match(question).hasMatch())return QStringLiteral("PENTA-mp-surface");
    if(reaction.match(question).hasMatch())return QStringLiteral("PENTA-mp-transient-reaction");
    if(transient.match(question).hasMatch())return QStringLiteral("PENTA-mp-transient-heat");
    if(reactions.match(question).hasMatch())return QStringLiteral("PENTA-mp-reactions");
    if(feedback.match(question).hasMatch())return QStringLiteral("PENTA-mp-feedback");
    if(joule.match(question).hasMatch())return QStringLiteral("PENTA-mp-joule");
    // The original strip project derives a uniform source from terminal power.
    if(question.contains(QStringLiteral("Joule heating"),Qt::CaseInsensitive)&&
       !question.contains(QStringLiteral("strip"),Qt::CaseInsensitive)&&
       !question.contains(QStringLiteral("uniform"),Qt::CaseInsensitive))
        return QStringLiteral("PENTA-mp-joule");
    if(equations.match(question).hasMatch())return QStringLiteral("PENTA-mp-equations");
    if(slab.match(question).hasMatch())return QStringLiteral("PENTA-mp-slab");
    if(results.match(question).hasMatch())return QStringLiteral("PENTA-mp-results");
    if(materials.match(question).hasMatch())return QStringLiteral("PENTA-mp-materials");
    if(components.match(question).hasMatch())return QStringLiteral("PENTA-mp-components");
    if(electric.match(question).hasMatch())return QStringLiteral("PENTA-mp-electric");
    if(heat.match(question).hasMatch())return QStringLiteral("PENTA-mp-heat");
    return {};
}

void multiphysicsContext(const QString& question, const QString& source, const auto& append) {
    static const QRegularExpression intent(QStringLiteral(R"(\b(?:multi[- ]?physics|penta(?:::|_)mp(?:_(?:model|fem|expressions|coupled|surface|transient|domain|interface|kinetics|observables|physics|assembly|time|idas|events|studies|checkpoint|refinement|transfer|estimation|convergence|basis|quadrature|geometry|spaces|projection|adaptation|goal|sampling|high_order|tensor|stress|hyperelasticity|thermomechanics|constitutive|mechanical_bc|block_solver|incompressibility|elasticity|deformation|field_sampling|flow_bc|flow|flow_transport|flow_coupled|flow_time|fluid_structure|streamlines|moving_mesh|moving_transport|dynamics|ale_flow|fsi|motion_view|nonlinear|weak|coupling_map|material_laws|weak_study|verification|builder|builder_catalog|scene|builder_study|preview|transform_edit|model_file|gizmo|resolved_ions|electrodiffusion|membrane|cell_domain|cell_motion|cellular))?|penta/(?:mp|coupled|expression|equations|surface|transient|evolution|domain|interfaces|kinetics|observables|physics|assembly|advanced|time|idas|events|studies|checkpoint|refinement|transfer|estimation|convergence|basis|quadrature|geometry|spaces|projection|adaptation|goal|sampling|high_order|mechanics|constitutive|deformation|flow|flow_transport|flow_time|fluid_structure|streamlines|moving_mesh|moving_transport|dynamics|ale_flow|fsi|motion_view|moving_restart|motion_restart|nonlinear|weak|coupling_map|material_laws|weak_study|verification|builder|builder_catalog|scene|builder_study|preview|transform_edit|model_file|gizmo|cell_host|resolved_ions|electrodiffusion|membrane|cell_domain|cell_motion|cellular)\.hpp)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression command(QStringLiteral("\\b(")+QString::fromLatin1(multiphysicsCommands)+
        QStringLiteral(")\\b"),QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression boundaries(QStringLiteral(R"(\b(?:boundar(?:y|ies)|Robin|periodic|insulated)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression units(QStringLiteral(R"(\b(?:units?|SI|thickness|materials?|fields?)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression examples(QStringLiteral(R"(\b(?:examples?|projects?|gallery)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    auto topic=multiphysicsTopic(question);
    auto calls=command.globalMatch(source);
    if(topic.isEmpty()&&!calls.hasNext()&&!intent.match(question).hasMatch())return;
    auto overview=reference(QStringLiteral("PENTA-multiphysics-modelling"));
    // Keep room for runnable lessons by selecting the requested section.
    const auto gallery=overview.text.indexOf(QStringLiteral("## Compare "));
    const auto host=overview.text.indexOf(QStringLiteral("## Use a mesh from C++"));
    static const QRegularExpression nativeHost(QStringLiteral(
        R"(\b(?:c\+\+|native|host|penta(?:::|/|_)))"),QRegularExpression::CaseInsensitiveOption);
    if(gallery>=0 && host>gallery){
        if(nativeHost.match(question).hasMatch()){
            overview.text=overview.text.mid(host);
            // Put the requested section first even with a short retrieval budget.
            const auto sections=overview.text.split(QStringLiteral("\n\n"));
            for(const auto& section:sections) if(question.contains(QStringLiteral("penta::mp_"))){
                const auto key=QRegularExpression(QStringLiteral("penta::mp_[a-z_]+")).match(question);
                if(key.hasMatch()&&section.contains(key.captured(0))){
                    overview.text.remove(section);
                    overview.text.prepend(section+QStringLiteral("\n\n"));
                    break;
                }
            }
        }
        else if(examples.match(question).hasMatch() && topic.isEmpty()){
            // Supply compact script paths so the complete gallery leaves room for runnable lessons.
            overview.text=overview.text.mid(gallery,host-gallery);
            static const QRegularExpression projectRow(QStringLiteral(R"(\| \[[^\n]*?\]\((examples/multiphysics/[^)]+)\) \|[^\n]*)"));
            overview.text.replace(QStringLiteral("| Project | What to check |\n| --- | --- |\n"),QString{});
            overview.text.replace(projectRow,QStringLiteral("- \\1"));
        }
        else {
            // Keep the runnable lesson intact when a specific topic is known.
            // The full project index belongs in gallery requests.
            const auto lessons=overview.text.indexOf(QStringLiteral("## Build a first study"));
            overview.text.truncate((!topic.isEmpty() || calls.hasNext()) && lessons>0 ? lessons : gallery);
        }
    }
    append(overview);
    static const QRegularExpression frames(QStringLiteral(
        R"(\b(?:bdf2|save_every|max_steps|saved (?:frames?|times?|snapshots?)|frame|step_iterations|step_backtracks)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression timeStudy(QStringLiteral(
        R"(\b(?:transient|backward[_ -]euler|capacity_unit|capacity|time[- ]dependent)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    if(topic.isEmpty()||topic==QStringLiteral("PENTA-mp-results")||topic==QStringLiteral("PENTA-mp-materials")){
        if(frames.match(question).hasMatch())topic=QStringLiteral("PENTA-mp-transient-reaction");
        else if(timeStudy.match(question).hasMatch())topic=QStringLiteral("PENTA-mp-transient-heat");
    }
    static const QRegularExpression nonlinear(QStringLiteral(
        R"(\b(?:jacobian|backtrack\w*|relaxation|segregated|fully[_ -]coupled|feedback)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    if((topic.isEmpty()||topic==QStringLiteral("PENTA-mp-results"))&&nonlinear.match(question).hasMatch())
        topic=QStringLiteral("PENTA-mp-feedback");
    if(topic.isEmpty()&&boundaries.match(question).hasMatch())topic=QStringLiteral("PENTA-mp-heat");
    if(topic.isEmpty()&&units.match(question).hasMatch())topic=QStringLiteral("PENTA-mp-materials");
    if(topic.isEmpty()&&examples.match(question).hasMatch()){
        append(reference(QStringLiteral("PENTA-mp-slab")));
        append(reference(QStringLiteral("PENTA-mp-electric")));
        append(reference(QStringLiteral("PENTA-mp-heat")));
        append(reference(QStringLiteral("PENTA-mp-joule")));
        append(reference(QStringLiteral("PENTA-mp-feedback")));
        append(reference(QStringLiteral("PENTA-mp-equations")));
        append(reference(QStringLiteral("PENTA-mp-reactions")));
        append(reference(QStringLiteral("PENTA-mp-transient-heat")));
        append(reference(QStringLiteral("PENTA-mp-transient-reaction")));
        append(reference(QStringLiteral("PENTA-mp-exchange")));
        append(reference(QStringLiteral("PENTA-mp-surface")));
        append(reference(QStringLiteral("PENTA-mp-domains")));
        append(reference(QStringLiteral("PENTA-mp-transfers")));
        append(reference(QStringLiteral("PENTA-mp-internal")));
        append(reference(QStringLiteral("PENTA-mp-kinetics")));
        append(reference(QStringLiteral("PENTA-mp-loads")));
        append(reference(QStringLiteral("PENTA-mp-probes")));
        append(reference(QStringLiteral("PENTA-mp-physics")));
        append(reference(QStringLiteral("PENTA-mp-capacitor")));
        append(reference(QStringLiteral("PENTA-mp-contact-power")));
        append(reference(QStringLiteral("PENTA-mp-species")));
        append(reference(QStringLiteral("PENTA-mp-chemistry")));
        append(reference(QStringLiteral("PENTA-mp-gating")));
        append(reference(QStringLiteral("PENTA-mp-forms")));
        append(reference(QStringLiteral("PENTA-mp-algebra")));
        append(reference(QStringLiteral("PENTA-mp-adaptive")));
        append(reference(QStringLiteral("PENTA-mp-initialisation")));
        append(reference(QStringLiteral("PENTA-mp-events")));
        append(reference(QStringLiteral("PENTA-mp-diagnostics")));
        append(reference(QStringLiteral("PENTA-mp-sequence")));
        append(reference(QStringLiteral("PENTA-mp-sweep")));
        append(reference(QStringLiteral("PENTA-mp-restart")));
        append(reference(QStringLiteral("PENTA-mp-spatial")));
        append(reference(QStringLiteral("PENTA-mp-refinement")));
        append(reference(QStringLiteral("PENTA-mp-indicators")));
        append(reference(QStringLiteral("PENTA-mp-replay")));
        append(reference(QStringLiteral("PENTA-mp-orders")));
        append(reference(QStringLiteral("PENTA-mp-curved")));
        append(reference(QStringLiteral("PENTA-mp-mixed")));
        append(reference(QStringLiteral("PENTA-mp-quadrature")));
        append(reference(QStringLiteral("PENTA-mp-remesh")));
        append(reference(QStringLiteral("PENTA-mp-hp")));
        append(reference(QStringLiteral("PENTA-mp-goal")));
        append(reference(QStringLiteral("PENTA-mp-solid")));
        append(reference(QStringLiteral("PENTA-mp-solid-loads")));
        append(reference(QStringLiteral("PENTA-mp-solid-materials")));
        append(reference(QStringLiteral("PENTA-mp-solid-mixed")));
        append(reference(QStringLiteral("PENTA-mp-solid-thermal")));
        append(reference(QStringLiteral("PENTA-mp-solid-swelling")));
        append(reference(QStringLiteral("PENTA-mp-hyperelastic")));
        append(reference(QStringLiteral("PENTA-mp-energy")));
        append(reference(QStringLiteral("PENTA-mp-solid-results")));
        append(reference(QStringLiteral("PENTA-mp-solid-movie")));
        append(reference(QStringLiteral("PENTA-mp-flow")));
        append(reference(QStringLiteral("PENTA-mp-flow-bc")));
        append(reference(QStringLiteral("PENTA-mp-flow-materials")));
        append(reference(QStringLiteral("PENTA-mp-flow-laminar")));
        append(reference(QStringLiteral("PENTA-mp-flow-force")));
        append(reference(QStringLiteral("PENTA-mp-flow-time")));
        append(reference(QStringLiteral("PENTA-mp-flow-paths")));
        append(reference(QStringLiteral("PENTA-mp-flow-transport")));
        append(reference(QStringLiteral("PENTA-mp-flow-heat")));
        append(reference(QStringLiteral("PENTA-mp-flow-solid")));
        append(reference(QStringLiteral("PENTA-mp-weak")));
        append(reference(QStringLiteral("PENTA-mp-global")));
        append(reference(QStringLiteral("PENTA-mp-weak-surface")));
        append(reference(QStringLiteral("PENTA-mp-weak-dae")));
        append(reference(QStringLiteral("PENTA-mp-weak-links")));
        append(reference(QStringLiteral("PENTA-mp-weak-materials")));
        append(reference(QStringLiteral("PENTA-mp-weak-solvers")));
        append(reference(QStringLiteral("PENTA-mp-weak-continuation")));
        append(reference(QStringLiteral("PENTA-mp-weak-product")));
        append(reference(QStringLiteral("PENTA-mp-weak-verify")));
        append(reference(QStringLiteral("PENTA-mp-moving-mesh")));
        append(reference(QStringLiteral("PENTA-mp-moving-transport")));
        append(reference(QStringLiteral("PENTA-mp-dynamics")));
        append(reference(QStringLiteral("PENTA-mp-vibration")));
        append(reference(QStringLiteral("PENTA-mp-ale")));
        append(reference(QStringLiteral("PENTA-mp-fsi")));
        append(reference(QStringLiteral("PENTA-mp-benchmark")));
        append(reference(QStringLiteral("PENTA-mp-motion-results")));
        append(reference(QStringLiteral("PENTA-mp-builder")));
        append(reference(QStringLiteral("PENTA-mp-builder-geometry")));
        append(reference(QStringLiteral("PENTA-mp-builder-gizmo")));
        append(reference(QStringLiteral("PENTA-mp-builder-file")));
        append(reference(QStringLiteral("PENTA-mp-builder-mesh")));
        append(reference(QStringLiteral("PENTA-mp-builder-physics")));
        append(reference(QStringLiteral("PENTA-mp-builder-source")));
        append(reference(QStringLiteral("PENTA-mp-builder-results")));
        append(reference(QStringLiteral("PENTA-mp-ions")));
        append(reference(QStringLiteral("PENTA-mp-pnp")));
        append(reference(QStringLiteral("PENTA-mp-patches")));
        append(reference(QStringLiteral("PENTA-mp-channels")));
        append(reference(QStringLiteral("PENTA-mp-compartments")));
        append(reference(QStringLiteral("PENTA-mp-cell-electric")));
        append(reference(QStringLiteral("PENTA-mp-cell-swelling")));
        append(reference(QStringLiteral("PENTA-mp-cell-host")));
    }
    const auto exact=command.match(question.trimmed());
    if(!topic.isEmpty()&&(!exact.hasMatch()||exact.capturedLength()!=question.trimmed().size()))
        append(reference(topic));
    QSet<QString> seen;
    while(calls.hasNext()&&seen.size()<5){
        const auto name=calls.next().captured(1).toLower();
        if(seen.contains(name))continue;
        seen.insert(name);
        append(reference(QStringLiteral("PENTA-command-")+name));
        if(seen.size()==1){
            auto lesson=multiphysicsTopic(name);
            static const QRegularExpression interfaceField(QStringLiteral(
                R"(\blocation\s*=\s*"interface")"));
            static const QRegularExpression restricted(QStringLiteral(
                R"(\b(?:domains\s*=\s*1|type\s*=\s*"domains"|selection\s*=))"));
            static const QRegularExpression changingLoad(QStringLiteral(
                R"(\b(?:value|coefficient)\s*=\s*["@])"));
            static const QRegularExpression kind(QStringLiteral(
                R"kind(\bmpphysics\s*\(\s*[\w.]+\s*,\s*"([a-z_]+)")kind"));
            static const QRegularExpression coordinate(QStringLiteral(
                R"kind(\b(?:type\s*=\s*"algebra"|coordinate\s*=))kind"));
            const auto studyTopic=multiphysicsStudyTopic(source);
            if(!studyTopic.isEmpty())
                lesson=studyTopic;
            else if(name==QStringLiteral("mpphysics")){
                const auto specific=multiphysicsTopic(kind.match(source).captured(1));
                if(!specific.isEmpty())lesson=specific;
            }else if(coordinate.match(source).hasMatch() && (name==QStringLiteral("mptransfer") ||
                     (name==QStringLiteral("mpfield") && restricted.match(source).hasMatch())))
                lesson=QStringLiteral("PENTA-mp-algebra");
            else if(name==QStringLiteral("mpfield") && interfaceField.match(source).hasMatch())
                lesson=QStringLiteral("PENTA-mp-internal");
            else if((name==QStringLiteral("mpfield") || name==QStringLiteral("mpstudy")) &&
                    restricted.match(source).hasMatch() && !source.contains(QStringLiteral("\"boundary\"")))
                lesson=QStringLiteral("PENTA-mp-domains");
            else if(name==QStringLiteral("mpboundary") && changingLoad.match(source).hasMatch())
                lesson=QStringLiteral("PENTA-mp-loads");
            else if(lesson==QStringLiteral("PENTA-mp-results")){
                if(frames.match(source).hasMatch())lesson=QStringLiteral("PENTA-mp-transient-reaction");
                else if(timeStudy.match(source).hasMatch())lesson=QStringLiteral("PENTA-mp-transient-heat");
            }
            append(reference(lesson));
        }
    }
}

QString cadTopic(const QString& question) {
    // A named project should take precedence over a generic operation such as
    // "mesh" or "loft" when the prompt names both.
    static const QRegularExpression cells(QStringLiteral(
        R"(\b(?:branched[- ]cells?|cell[- ](?:with[- ])?(?:an?[- ])?(?:nucleus|organelles?)|neurons?[- ]with[- ]dendrites|dendritic (?:tree|arbor)|vascular[- ]bifurcations?|cell cutaway)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression design(QStringLiteral(
        R"(\b(?:(?:mechanical|involute|spur)[- ]gears?|turbine[- ]blades?|heat[- ]?sinks?|helical[- ]coils?)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression applications(QStringLiteral(
        R"(\b(?:microfluidic[- ]mixers?|(?:electromagnetic|coaxial)[- ]cavit(?:y|ies)|porous[- ]materials?|(?:multi[- ]?layer(?:ed)?|layered)[- ](?:spheres?|spherical[- ]domains?))\b)"),
        QRegularExpression::CaseInsensitiveOption);
    if(cells.match(question).hasMatch())return QStringLiteral("PENTA-cad-cells");
    if(design.match(question).hasMatch())return QStringLiteral("PENTA-cad-design");
    if(applications.match(question).hasMatch())return QStringLiteral("PENTA-cad-applications");
    static const QRegularExpression exchange(QStringLiteral(
        R"(\b(?:cad(?:read|write|sew|meshwrite)|IGES|BREP|STEP files?|STEP models?|\.stp|VTK (?:files?|export)|sew(?:ing)? faces|CAD (?:exchange|import|export))\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression groups(QStringLiteral(
        R"(\b(?:cadgroups|region_map|boundary_map|(?:boundary|region|interface) (?:tags?|groups?|IDs?)|(?:CAD|mesh) (?:to |for )?(?:FEM|finite elements?)|mesh interfaces?)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression meshing(QStringLiteral(
        R"(\b(?:cadmesh|cadplot|refine_box|Gmsh|mesh (?:quality|generation|size)|(?:volume|surface|triangular|tetrahedral|planar) mesh(?:es|ing)?|(?:generate|create|refine) (?:an? |the )?(?:(?:2D|3D) )?mesh)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression profiles(QStringLiteral(
        R"(\b(?:cad(?:extrude|revolve|loft|sweep)|extrud\w*|extrusion|loft(?:s|ing|ed)?|sweep (?:an? |the )?(?:face|profile)|revolv\w* (?:an? |the )?(?:face|profile))\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression operations(QStringLiteral(
        R"(\b(?:cad(?:union|intersect|difference|fragment|translate|rotate|scale|mirror|fillet|chamfer)|fillet\w*|chamfer\w*|(?:cut|drill|subtract) (?:an? |the )?(?:hole|bore|cylinder)|boolean (?:solids?|difference|union|cut|intersection)|(?:union|intersection|difference) of (?:two )?(?:shapes|solids|boxes|disks))\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression primitives(QStringLiteral(
        R"(\b(?:cad(?:rectangle|disk|ellipse|polygon|box|sphere|cylinder|cone|torus)|CAD primitives?|(?:make|build|create) (?:an? |the )?(?:solid |3D |2D )?(?:box|cylinder|disk|sphere|torus|cone|ellipse|polygon|rectangle))\b)"),
        QRegularExpression::CaseInsensitiveOption);
    if(exchange.match(question).hasMatch())return QStringLiteral("PENTA-cad-exchange");
    if(groups.match(question).hasMatch())return QStringLiteral("PENTA-cad-fem");
    if(meshing.match(question).hasMatch())return QStringLiteral("PENTA-cad-meshing");
    if(profiles.match(question).hasMatch())return QStringLiteral("PENTA-cad-profiles");
    if(operations.match(question).hasMatch())return QStringLiteral("PENTA-cad-operations");
    if(primitives.match(question).hasMatch())return QStringLiteral("PENTA-cad-primitives");
    return {};
}

void cadContext(const QString& question, const QString& source, const auto& append) {
    static const QRegularExpression intent(QStringLiteral(
        R"(\b(?:CAD|Open ?CASCADE|OCCT|geometry and meshing|solid modelling|solid modeling|(?:2D|3D) geometry)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression command(QStringLiteral("\\b(")+QString::fromLatin1(cadCommands)+
        QStringLiteral(")\\b"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression examples(QStringLiteral(
        R"(\b(?:CAD|geometry(?: and meshing)?) (?:examples?|projects?|gallery)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    const auto topic=cadTopic(question);
    const bool browse=topic.isEmpty()&&examples.match(question).hasMatch();
    auto calls=command.globalMatch(source);
    if(!browse&&topic.isEmpty()&&!calls.hasNext()&&!intent.match(question).hasMatch())return;
    append(reference(QStringLiteral("PENTA-geometry-and-meshing")));
    if(browse){
        append(reference(QStringLiteral("PENTA-cad-cells")));
        append(reference(QStringLiteral("PENTA-cad-design")));
        append(reference(QStringLiteral("PENTA-cad-applications")));
    }
    const auto exact=command.match(question.trimmed());
    if(!topic.isEmpty()&&(!exact.hasMatch()||exact.capturedLength()!=question.trimmed().size()))
        append(reference(topic));
    QSet<QString> seen;
    while(calls.hasNext()&&seen.size()<5) {
        const auto name=calls.next().captured(1).toLower();
        if(seen.contains(name))continue;
        seen.insert(name);
        append(reference(QStringLiteral("PENTA-command-")+name));
        if(seen.size()==1)append(reference(cadTopic(name)));
    }
}

QString signalTopic(const QString& source) {
    static const QRegularExpression algebra(QStringLiteral(
        R"(\b(?:(?:algebra|pentarnion|quaternion|octonion|Clifford)[- ]valued (?:signals?|filtering|Fourier|FFT|wavelets?|signal processing)|(?:FFT|filter\w*|wavelets?) (?:of |on |for )?(?:an? )?(?:algebra|pentarnion|quaternion|octonion|Clifford)(?:s|[- ]valued)?)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression wavelets(QStringLiteral(
        R"(\b(?:dwt|idwt|wavedec|waverec|Daubechies|Haar|wavelet(?:s| decomposition| transform| reconstruction)?)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression resampling(QStringLiteral(
        R"(\b(?:decimate|decimation|sample[- ]rate (?:conversion|change|reduction)|rational (?:signal )?resampling|resampl\w* (?:an? )?(?:signal|audio|time series)|downsampling|upsampling|anti[- ]alias(?:ing)?)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression filtering(QStringLiteral(
        R"(\b(?:fir1|butter|cheby1|cheby2|ellip|iirnotch|iirpeak|filtfilt|filterstate|freqz|impz|FIR|IIR|Butterworth|Chebyshev (?:filter|design)|digital filter(?:s|ing| design)?|zero[- ]phase|frequency response|impulse response|bandpass|bandstop|notch filter)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression fourier(QStringLiteral(
        R"(\b(?:fft(?:2|n)?|ifft(?:2|n)?|Fourier(?: transforms?)?|pwelch|Welch|spectrogram|istft|STFT|cpsd|mscohere|autocorr|findpeaks|peakprops|power spectr\w*|cross[- ]spectr\w*|spectral density|spectral analysis|spectral coherence|peak prominence)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    if(algebra.match(source).hasMatch())return QStringLiteral("PENTA-signal-algebra");
    if(wavelets.match(source).hasMatch())return QStringLiteral("PENTA-signal-wavelets");
    if(resampling.match(source).hasMatch())return QStringLiteral("PENTA-signal-resampling");
    if(filtering.match(source).hasMatch())return QStringLiteral("PENTA-signal-filtering");
    if(fourier.match(source).hasMatch())return QStringLiteral("PENTA-signal-fourier");
    return {};
}

void signalContext(const QString& question, const QString& source,
                   const auto& append) {
    static const auto commandNames=QStringLiteral(
        "fft|ifft|fft2|ifft2|fftn|ifftn|pwelch|spectrogram|istft|cpsd|mscohere|autocorr|findpeaks|peakprops|"
        "fir1|butter|cheby1|cheby2|ellip|iirnotch|iirpeak|filter|filterstate|filtfilt|freqz|impz|resample|decimate|dwt|idwt|wavedec|waverec");
    static const QRegularExpression exact(QStringLiteral("^(?:")+commandNames+QStringLiteral(")$"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression call(QStringLiteral("\\b(")+commandNames+QStringLiteral(")\\s*\\("),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression intent(QStringLiteral(R"(\b(?:signal processing|digital signal processing|DSP)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    const auto topic=signalTopic(question);
    auto calls=call.globalMatch(source);
    const bool exactQuery=exact.match(question.trimmed()).hasMatch();
    if(!exactQuery&&!calls.hasNext()&&topic.isEmpty()&&!intent.match(question).hasMatch())return;
    append(reference(QStringLiteral("PENTA-signal-processing")));
    if(exactQuery)append(reference(QStringLiteral("PENTA-command-")+question.trimmed().toLower()));
    else if(!topic.isEmpty())append(reference(topic));
    QSet<QString> seenCommands;
    while(calls.hasNext()&&seenCommands.size()<5) {
        const auto command=calls.next().captured(1).toLower();
        if(seenCommands.contains(command))continue;
        seenCommands.insert(command);
        append(reference(QStringLiteral("PENTA-command-")+command));
        if(topic.isEmpty()){
            if(command==QStringLiteral("filter"))append(reference(QStringLiteral("PENTA-signal-filtering")));
            else if(command==QStringLiteral("resample"))append(reference(QStringLiteral("PENTA-signal-resampling")));
            else append(reference(signalTopic(command)));
        }
    }
}

QString statisticsTopic(const QString& source) {
    static const QRegularExpression bootstrap(QStringLiteral(
        R"(\b(?:bootstrap(?:ping)?|resampl(?:e|es|ing)|moving[- ]block|circular[- ]block|stationary[- ]block|iid samples?|bootstrap intervals?)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression bayesian(QStringLiteral(
        R"(\b(?:bayesian|bayes_[a-z_]+|posterior(?:s| sampling)?|Markov chain Monte Carlo|MCMC|Hamiltonian Monte Carlo|HMC|Metropolis|slice sampling|information gain|experiment design|R-hat|ESS)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression sensitivity(QStringLiteral(
        R"(\b(?:global sensitivity|variance decomposition|Shapley(?: effects?)?|shapley_[a-z_]+|Sobol)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression distributions(QStringLiteral(
        R"(\b(?:probability distributions?|distributions?|probability densit(?:y|ies)|distribution fitting|cumulative distribution functions?|cdf|distpdf|distcdf|distinv|distrand|normpdf|normcdf|norminv|random samples?|seeded (?:draws|samples|sampling))\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression inference(QStringLiteral(
        R"(\b(?:statistical inference|regression|curve[- ]fitting|curvefit|lsqfit|lsqnonlin|odefit|pdefit|(?:ode|pde)(?:profilefit|multistartfit|fitbootstrap)|predictionbands|propagateprediction|profileinterval|identifiability|confidence bands?|prediction bands?|profile likelihood|parameter uncertainty|likelihoods?|robust fit(?:ting)?)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression descriptive(QStringLiteral(
        R"(\b(?:descriptive statistics|sample variance|population variance|variance|standard deviation|stddev|covariance|sample mean|arithmetic mean|median|quartiles?|quantiles?|histograms?|histplot)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    if(bootstrap.match(source).hasMatch())return QStringLiteral("PENTA-statistics-bootstrap");
    if(bayesian.match(source).hasMatch())return QStringLiteral("PENTA-statistics-bayesian");
    if(sensitivity.match(source).hasMatch())return QStringLiteral("PENTA-statistics-sensitivity");
    if(distributions.match(source).hasMatch())return QStringLiteral("PENTA-statistics-distributions");
    if(inference.match(source).hasMatch())return QStringLiteral("PENTA-statistics-inference");
    if(descriptive.match(source).hasMatch())return QStringLiteral("PENTA-statistics-descriptive");
    return {};
}

QString statisticsCommandNames() {
    return QStringLiteral(
        "mean|median|variance|stddev|covariance|quantile|histogram|histplot|"
        "normpdf|normcdf|norminv|distpdf|distcdf|distinv|distrand|bootstrap|"
        "lsqfit|lsqnonlin|curvefit|odefit|pdefit|odemultistartfit|odeprofilefit|odefitbootstrap|"
        "pdemultistartfit|pdeprofilefit|pdefitbootstrap|predictionbands|propagateprediction|"
        "profileinterval|identifiability|coveragefit|structuralidentifiability|"
        "bayes_discrete|bayes_design|bayes_adaptive_design|bayes_linear_gaussian|"
        "bayes_gaussian_design|bayes_gaussian_hierarchical|bayes_gaussian_schedule|bayes_trajectory_design|"
        "bayes_metropolis|bayes_slice|bayes_hmc|bayes_hierarchical_hmc|"
        "shapley_gaussian|shapley_gaussian_quadratic|shapley_gaussian_polynomial|"
        "shapley_student_t|shapley_polynomial_density|shapley_finite|sensitivity");
}

void statisticsContext(const QString& question, const QString& input,
                       const auto& append) {
    static const QRegularExpression intent(QStringLiteral(
        R"(\b(?:statistics|statistical|probability|hypothesis tests?|t[- ]tests?|anova(?:1|2)?|ttest2?|chi[- ]square tests?|nonparametric tests?|rank sum tests?|kolmogorov[- ]smirnov|multiple comparisons?|fitlm|fitglm|fitdist|corrcoef|principal component analysis|PCA|kmeans|clustering|discriminant analysis|survival analysis|kernel density estimation|ksdensity|mixed[- ]effects models?)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression exact(
        QStringLiteral("^(?:%1)$").arg(statisticsCommandNames()),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression call(
        QStringLiteral(R"(\b(%1)\s*\()").arg(statisticsCommandNames()),
        QRegularExpression::CaseInsensitiveOption);
    auto topic = statisticsTopic(question);
    const bool exactQuery = exact.match(question.trimmed()).hasMatch();
    auto calls = call.globalMatch(input);
    if(!exactQuery&&!calls.hasNext()&&topic.isEmpty()&&!intent.match(question).hasMatch())
        return;

    // Keep the toolbox contract in the foreground even for questions about
    // MATLAB-only procedures. Only current catalogue commands can be appended.
    append(reference(QStringLiteral("PENTA-statistics")));
    if(exactQuery) {
        append(reference(QStringLiteral("PENTA-command-")+question.trimmed().toLower()));
        if(topic.isEmpty()&&question.trimmed().compare(QStringLiteral("mean"),Qt::CaseInsensitive)==0)
            topic=QStringLiteral("PENTA-statistics-descriptive");
    } else if(!topic.isEmpty()) {
        append(reference(topic));
    }
    QSet<QString> seenCommands;
    while(calls.hasNext()&&seenCommands.size()<24) {
        const auto name=calls.next().captured(1).toLower();
        if(seenCommands.contains(name))continue;
        seenCommands.insert(name);
        append(reference(QStringLiteral("PENTA-command-")+name));
        if(topic.isEmpty())topic=statisticsTopic(name);
    }
    if(!topic.isEmpty())append(reference(topic));
}

}
QString version(){return QStringLiteral("pentarnion-local-language-0.2");}
QString coreReference(){return QStringLiteral("Pentarnion Studio uses checked .p source, explicitly ordered nonassociative algebra operations, cached native scientific callbacks and explicit execution. A native function compiles supported Pentarnion code. Import extension loads a checked manifest for an externally built Windows or Linux module. Worksheets support typed symbolic values and equations. Collections declare prototypes and return updated values. Value classes use single inheritance, explicit overrides and interface contracts. Use try/catch and typed error values for recoverable failures. Path values and the fs namespace support file and directory operations. The text and regex namespaces provide Unicode string processing and pattern matching. The serialize namespace round-trips checked data and value classes in JSON and binary archives. Foreground input(prompt) reads a real number and input(prompt, \"s\") reads literal text. Statistics covers real data, the documented probability distributions, seeded resampling, curve and model fitting, Bayesian inference and sensitivity. Dedicated classical tests, ANOVA, distribution fitting and PCA are unavailable in the current toolbox; use the documented primitives with explicit assumptions or explain the limitation. Interpolation provides one-dimensional and grid-based nearest, linear and cubic methods, scattered interpolation and Gaussian RBF smoothing, and coordinatewise algebra-valued samples. Ordered real basis coordinates are preserved, with no built-in manifold constraint. Signal processing provides ordinary and multidimensional split Fourier transforms, PSD and STFT, FIR and IIR filter design and analysis, anti-aliased sample-rate conversion and discrete wavelet reconstruction. Filtering, resampling, wavelets and split Fourier transforms also support algebra-valued signals using their real basis coefficients. An external Fourier imaginary unit is distinct from each algebra basis. Multiphysics Modelling supports stationary and transient equations on named mesh regions. Use mpstudy with a comma-separated field list, mpcouple for spatial Joule heating and mpresult to select a field. Stationary feedback requires segregated or fully coupled solves. Transient studies use fully coupled backward Euler or BDF2 with step, or adaptive domain BDF with method=\"bdf\", rtol, atol and output_times. Adaptive Newton limits are max_iterations (default 8) per step and max_ic_iterations (default 15) at initialisation, each 1 to 1000. Omit tolerance, absolute_tolerance, relaxation, scales and max_backtracks for adaptive studies. Check mesh convergence with mpconvergence(study) on a fixed geometry. For local refinement use mpsolve(study,options(spatial_adaptive=true)). Inspect spatial_converged and spatial_status. mpconvergence repeats the interval per mesh. For a single transient solve with scheduled refinement set adapt_times in mpstudy and inspect adapt_history. For quadratic fields specify order=2 or orders=[2,1] per pair of fields. Use geometry_order=2 in cadmesh for curved walls. Keep field_orders distinct from BDF time orders. mpconvergence supports refinement=\"hp\" and stationary mean or integral goals with indicator=\"goal\". Use initial_solution to start from equilibrium, mpevent to set a parameter at a time or mean crossing, mpplot to inspect steps, and mpsweep for paired or Cartesian study inputs. Save a transient domain result with mpsave, read it with mpload and restart with mpresume. Put volume fields before boundary fields and use mpexchange for conservative transfer. For scalar domain studies mpphysics creates a field and its law from physical coefficients. For stationary solid_mechanics use a vector displacement, mpforce for support reactions, mpslice for sections and mpenergy for a custom strain energy. Use mpcoupling for thermal_expansion or chemical_swelling. Load steps are stationary increments. Retain mpmaterial on every region. For incompressible fluids, solve creeping_flow or laminar_flow with P2 velocity and P1 pressure. mpflowrate is positive outward and mpforce gives fluid force on the wall. For a transient flow use mpframe, mpstreamline for an instantaneous trace and mppathline for a trajectory. Use fluid_transport to advect heat, species or independent algebra coordinates, buoyancy for thermal feedback and fluid_load for one-way transfer to a solid on a fixed geometry. Use mpunknown, mpweak and mpessential for straight P1 weak systems. Add material properties with mplaw, ordered products with mpweakproduct and mesh transfer with mplink. Use mpweaksolve for these models. Use mpions for 1D ionic transport on a display mesh, mpmembrane for independent patches in ms and mV, and mpcell for 3D compartments, uniform swelling or resolved PNP in seconds and volts. Check units, sol.metrics, sol.traces and sol.solutions. Resolved PNP uses blocking electrodes on the x faces. Use mpslice on mpcell fields with plane, position in mesh units and optional frame. Use mpplot with field=\"displacement\", coordinate=1 and deformation_scale=1 for swelling. Use cellular traces for jumps since nodal plots average across interfaces. Keep host kinetic callbacks in native C++. Check weak fields with mpverify and mporder. State tangents use automatic differentiation. Parameter sensitivities use centred re-solves. For prescribed motion use mpmotion, mpale for flow and mpmovingtransport for conservative bulk and surface fields. Use mpdynamics for vibration, relaxation and harmonic response. For two-way fluid–structure interaction use mpfsi with separate models on coincident boundaries. mpfsibenchmark covers stationary FSI1 and FSI2 startup. Distinguish condensed Newton from a global assembled tangent. Use electric_currents for Joule losses and electrostatics for charge. Sum joule_bulk and joule_contact once via joule_power. Use mpreaction to give co-located species one rate with signed stoichiometry. For algebra-valued region fields give each real coordinate a separate mpequation and transfer by coordinate. In domain studies restrict mpfield with selection, put internal states on location=interface, and use mptransfer for conservative transfer. Local ODE rates and algebraic constraints use mpkinetics. Use mpparameter for constants, mpjump for the first trace minus the second and mpprobe for saved point values. Model Builder uses a declarative .p subset. Use Modelling > Model Builder for the templates and Open from Editor for import. Expand a geometry body for Dimensions, Position, Rotation in degrees and uniform Scale. Show Transformation History reveals individual operations. The cadrotate command takes radians. Keep procedural code in the editor. Use the supplied versioned local sections for exact syntax and do not invent MATLAB syntax merely because the UI resembles MATLAB.");}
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
        R"(\b(?:ODEs?|ordinary differential equations?)\b|\b(?:odesolve|deval)\s*\()"),
        QRegularExpression::CaseInsensitiveOption);
    if (serializationUse.match(input).hasMatch()) append(reference(QStringLiteral("PENTA-core-serialization")));
    if (optimisationUse.match(question).hasMatch()) append(reference(QStringLiteral("PENTA-optimisation")));
    multiphysicsContext(question.left(256),input,append);
    cadContext(question.left(256),input,append);
    if (pdeUse.match(question).hasMatch()) append(reference(QStringLiteral("PENTA-pde")));
    if (odeUse.match(question).hasMatch()) {
        append(reference(QStringLiteral("PENTA-ode")));
        static const QRegularExpression methodUse(QStringLiteral(
            R"(\b(?:BDF\d*|Euler|step(?:s| size)?|method|integrator|tolerances?)\b)"),
            QRegularExpression::CaseInsensitiveOption);
        if (methodUse.match(question).hasMatch()) append(reference(QStringLiteral("PENTA-ode-methods")));
    }
    signalContext(question.left(256),input,append);
    interpolationContext(question.left(256),input,append);
    statisticsContext(question.left(256),input,append);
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
    static const QRegularExpression specialFunctionIntent(QStringLiteral(
        R"(\b(?:special functions?|gamma function|Bessel|Airy|Fresnel|hypergeometric|elliptic integral|Jacobi elliptic|orthogonal polynomial|polylogarithm|dilogarithm|Riemann zeta|Hurwitz zeta)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression specialFunctionCall(QStringLiteral(
        R"(\b(gamma|rgamma|loggamma|digamma|zeta|hurwitzzeta|erf|erfc|erfi|erfcx|sinpi|cospi|sincpi|fresnels|fresnelc|airyai|airybi|besselj|bessely|besseli|besselk|hypergeometric0f1|hypergeometric1f1|hypergeometric2f1|tricomi|dilog|beta|gammainc|gammaincc|betainc|ellipk|ellipe|ellipf|ellipeinc|jacobisn|jacobicn|jacobidn|legendre|chebyshevt|chebyshevu|hermite|laguerre|hurwitz_zeta|fresnel_s|fresnel_c|airy_ai|airy_bi|bessel_j|bessel_y|bessel_i|bessel_k|hypergeometric_0f1|hypergeometric_1f1|hypergeometric_2f1|tricomi_u|special_function_enclosure|hypergeometric_series|gauss_series)(?=\s*\(|\s*$))"),
        QRegularExpression::CaseInsensitiveOption);
    auto specialCalls=specialFunctionCall.globalMatch(input);
    if(specialCalls.hasNext()||specialFunctionIntent.match(question).hasMatch()){
        append(reference(QStringLiteral("PENTA-special-functions")));
        while(specialCalls.hasNext()&&result.size()<maximum)
            append(reference(QStringLiteral("PENTA-command-")+specialCalls.next().captured(1).toLower()));
        static const QRegularExpression algebraIntent(QStringLiteral(
            R"(\b(?:algebras?|quaternions?|pentarnions?|octonions?|sedenions?|Clifford|nonassociative|non-associative|split-complex|dual numbers?)\b)"),
            QRegularExpression::CaseInsensitiveOption);
        if(algebraIntent.match(input).hasMatch())
            append(reference(QStringLiteral("PENTA-special-functions-algebra")));
        static const QRegularExpression certifiedIntent(QStringLiteral(
            R"(\b(?:certified|certification|enclosures?|intervals?|mixed partials?|formal series|Taylor series|special_function_enclosure)\b)"),
            QRegularExpression::CaseInsensitiveOption);
        if(certifiedIntent.match(input).hasMatch())
            append(reference(QStringLiteral("PENTA-special-functions-certified")));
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
        if(ref.id==QStringLiteral("PENTA-multiphysics-modelling"))return {
            QStringLiteral("How do I check the heat flux and joint temperature in the multilayer slab?"),
            QStringLiteral("What changes when I add thermal contact resistance?"),
            QStringLiteral("How do I calculate total current from the conducting block solution?"),
            QStringLiteral("How do I use the electrical power for Joule heating in a strip?"),
            QStringLiteral("How do I transfer spatial Joule heating and check electrothermal feedback?"),
            QStringLiteral("How do I check the total source in coupled reaction-diffusion equations?"),
            QStringLiteral("How do I compare BDF2 and backward Euler in a transient reaction?"),
            QStringLiteral("How can I verify mass conservation during membrane exchange?"),
            QStringLiteral("How do I restrict a field to one subdomain?"),
            QStringLiteral("How do I use mptransfer with an internal membrane?"),
            QStringLiteral("How do I couple a distributed ODE to a local algebraic constraint?"),
            QStringLiteral("How do I compare a probe with a field average?"),
            QStringLiteral("Which physics interfaces can I use?"),
            QStringLiteral("How do I account for contact heating?"),
            QStringLiteral("How can I model a chemical reaction with mpreaction?"),
            QStringLiteral("How do I set output times for adaptive BDF with mpstudy?"),
            QStringLiteral("How can I initialise algebraic fields in an electrothermal study?"),
            QStringLiteral("How can I use mpevent to switch off a heater at a temperature threshold?"),
            QStringLiteral("How do I plot the accepted time steps with mpplot?"),
            QStringLiteral("How do I start a transient study from equilibrium?"),
            QStringLiteral("Can I use mpsweep to compare conductivity values with continuation?"),
            QStringLiteral("How do I resume a saved multiphysics study with mpresume?"),
            QStringLiteral("How do I check mesh convergence with mpconvergence?"),
            QStringLiteral("How does mark_fraction affect adaptive mesh refinement?"),
            QStringLiteral("How do I choose indicator_fields for Joule heating?"),
            QStringLiteral("How do I check mesh convergence for a transient study?"),
            QStringLiteral("How can I run a quadratic heat transfer simulation using mpstudy?"),
            QStringLiteral("How does geometry_order affect a curved cylinder?"),
            QStringLiteral("How do I assign mixed orders to species in mpstudy?"),
            QStringLiteral("How do I select quadrature for a multiphysics study?"),
            QStringLiteral("How do I use adapt_times to refine during a transient study?"),
            QStringLiteral("How does hp refinement choose between h and p?"),
            QStringLiteral("How do I request a goal-oriented error estimate for the mean?"),
            QStringLiteral("How do I solve a cantilever beam in plane stress?"),
            QStringLiteral("How do I check the support reaction with mpforce?"),
            QStringLiteral("How do I specify orthotropic elastic constants?"),
            QStringLiteral("How do I avoid volumetric locking in a nearly incompressible solid?"),
            QStringLiteral("How do I connect Joule heating to thermal expansion?"),
            QStringLiteral("How does chemical swelling change displacement?"),
            QStringLiteral("How do I solve Neo-Hookean compression with load_steps?"),
            QStringLiteral("How do I define a strain energy with mpenergy?"),
            QStringLiteral("How do I inspect von Mises stress in a slice?"),
            QStringLiteral("How can I animate a deformation in a solid?"),
            QStringLiteral("How do I solve Stokes flow in a narrow channel?"),
            QStringLiteral("How do I specify a velocity inlet and no-slip walls?"),
            QStringLiteral("How do I specify a non-Newtonian viscosity?"),
            QStringLiteral("How do I initialise a Navier–Stokes cavity study?"),
            QStringLiteral("How do I measure drag and lift on a cylinder?"),
            QStringLiteral("How do I view transient flow with mpframe?"),
            QStringLiteral("How do I draw streamlines with mpstreamline?"),
            QStringLiteral("How do I connect a tracer to fluid_transport?"),
            QStringLiteral("How do I set buoyancy for natural convection?"),
            QStringLiteral("How do I transfer fluid_load to an elastic strip?"),
            QStringLiteral("How do I compute a Nernst potential with mpions?"),
            QStringLiteral("How do I resolve a 3D Poisson–Nernst–Planck double layer?"),
            QStringLiteral("How do I integrate membrane capacitance in mpmembrane?"),
            QStringLiteral("Show a Hodgkin-Huxley spike and a Markov channel."),
            QStringLiteral("How can I model nuclear calcium exchange?"),
            QStringLiteral("How do I simulate a branched cell with extracellular electrodiffusion?"),
            QStringLiteral("How do I model osmotic swelling of a cell?"),
            QStringLiteral("How do I supply custom channel kinetics in a C++ host?"),
            QStringLiteral("How do I specify a weak PDE with mpweak?"),
            QStringLiteral("How do I use mplink on nonmatching meshes?"),
            QStringLiteral("How can I use matrix-free Newton with mpweaksolve?"),
            QStringLiteral("Can mpweakproduct preserve quaternion multiplication order?"),
            QStringLiteral("How do I estimate convergence order with mporder?"),
            QStringLiteral("How do I use mpmotion to check geometric conservation?"),
            QStringLiteral("How do I use mpmovingtransport on a growing cell?"),
            QStringLiteral("How do I compute viscoelastic relaxation with mpdynamics?"),
            QStringLiteral("How do I find membrane frequencies with modal analysis?"),
            QStringLiteral("How do I set moving_wall on an oscillating cylinder?"),
            QStringLiteral("How do I use mpfsi for two-way fluid structure interaction?"),
            QStringLiteral("How do I reproduce the Turek–Hron FSI1 benchmark?"),
            QStringLiteral("How do I animate a moving mesh and plot interface work?"),
            QStringLiteral("How can I change the temperature in Model Builder?"),
            QStringLiteral("How do I pick a boundary in Model Builder?"),
            QStringLiteral("How do I set up materials in Model Builder?"),
            QStringLiteral("How can I edit Model Builder source?"),
            QStringLiteral("How can I export an animation from Model Builder?")};
        if(ref.id==QStringLiteral("PENTA-geometry-and-meshing"))return {
            QStringLiteral("Show how to cut a hole in a plate and refine the mesh near the hole."),
            QStringLiteral("How can I inspect boundary groups before passing tetrahedra to femsolve3?"),
            QStringLiteral("How does the branched cell example reveal the nucleus while keeping both mesh regions?")};
        if(ref.id==QStringLiteral("PENTA-signal-processing"))return {
            QStringLiteral("Show a digital filter design and verify its frequency response."),
            QStringLiteral("How do I transform and reconstruct an algebra-valued signal?")};
        if(ref.id==QStringLiteral("PENTA-interpolation"))return {
            QStringLiteral("Show a periodic cubic spline with matching endpoint values."),
            QStringLiteral("How do I interpolate a quaternion-valued sampled field?")};
        if(ref.id==QStringLiteral("PENTA-statistics"))return {
            QStringLiteral("Show a seeded probability-distribution and bootstrap example."),
            QStringLiteral("Which statistical assumptions and inference methods apply to my data?")};
        if(ref.id==QStringLiteral("PENTA-special-functions"))return {
            QStringLiteral("Show a Gamma function example on a complex value and a Pentarnion."),
            QStringLiteral("Which special functions support certified complex enclosures?")};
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
