// Search/presentation pattern adapted from GTG Cell Studio's offline Help.
#include "ide/assistant/offline_help.hpp"
#include "ide/worksheet_format.hpp"
#include "ide/assistant/help_article_browser.hpp"
#include "ide/assistant/help_navigation.hpp"
#include "runtime/help_catalog.hpp"
#include <QAction>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDir>
#include <QHash>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QRegularExpression>
#include <QSet>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStyle>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTextCursor>
#include <QTimer>
#include <QToolBar>
#include <QTabWidget>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <mutex>
#include <utility>
namespace penta::assistant {
namespace {
std::mutex referenceMutex;
QList<CopilotReference> documentation;
QString normalized(QString text){text=text.toCaseFolded();text.replace(QRegularExpression(QStringLiteral("[^\\p{L}\\p{N}_]+")),QStringLiteral(" "));return text.simplified();}
QString commandExample(const QString& name){
    if(name==QStringLiteral("input"))return QStringLiteral(R"HELP(real amplitude = input("Enter an amplitude: ");
string label = input("Enter a label: ", "s");
display(label, amplitude * amplitude);
)HELP");
    if(name==QStringLiteral("display"))return QStringLiteral("display([1,100]);\npentarnion p=1+i+j;\ndisplay(\"p =\",p);\n");
    if(QStringList{QStringLiteral("sin"),QStringLiteral("cos"),QStringLiteral("exp"),QStringLiteral("sinh"),QStringLiteral("cosh")}.contains(name))return QStringLiteral("use_algebra(\"A_gamma\",gamma=1);\nreal angle=0.5;\ndisplay(sin(angle),cos(angle));\npentarnion p=0.1+0.2*i;\ndisplay(exp(p));\n");
    if(QStringList{QStringLiteral("figure"),QStringLiteral("plot2"),QStringLiteral("plot3"),QStringLiteral("title"),QStringLiteral("xlabel"),QStringLiteral("ylabel"),QStringLiteral("zlabel"),QStringLiteral("caption")}.contains(name))return QStringLiteral("use_algebra(\"A_gamma\",gamma=1);\npentarnion p=1+i+j+ell;\npentarnion q=1-i+j-ell;\nfigure(1,\"Name\",\"Pentarnion vectors\",\"NumberTitle\",\"off\");\nplot3(\"i\",\"j\",\"k\",p,q,p+q,p*q);\ntitle(\"Addition and ordered multiplication\");\nxlabel(\"$i$\");ylabel(\"$j$\");zlabel(\"$k$\");\n");
    if(QStringList{QStringLiteral("matrix"),QStringLiteral("vector"),QStringLiteral("zeros"),QStringLiteral("ones"),QStringLiteral("eye")}.contains(name))return QStringLiteral("matrix A=[1,2;3,4];\nmatrix x=[2;1];\nmatrix b=A*x;\ndisplay(\"A*x =\",b);\n");
    if(name==QStringLiteral("odesolve"))return QStringLiteral("use_algebra(\"A_gamma\",gamma=1);\node decay(t,pentarnion p;real rate){\n    p'=-rate*p;\n}\nsolution s=odesolve(decay,p=1+i,rate=0.5,\n    t0=0,t1=2,sample_step=0.02,\n    method=\"bdf\",jacobian=\"analytic\");\ndisplay(s);\nfigure(1);plot(s.t,coeff(s.p,0));\n");
    if(name==QStringLiteral("function")||name==QStringLiteral("return"))return QStringLiteral("function real square(real x){return x*x;}\ndisplay(square(3));\n");
    if(name==QStringLiteral("if")||name==QStringLiteral("else"))return QStringLiteral("real x=3;\nif(x>0){display(\"positive\");}\nelse{display(\"non-positive\");}\n");
    if(name==QStringLiteral("syms")||name==QStringLiteral("symexact")||name==QStringLiteral("mathdisplay"))
        return QStringLiteral("real x;\nmathdisplay(diff(symexact(1/3)*x^3,x));\n");
    if(name==QStringLiteral("symelement")||name==QStringLiteral("symcomponents"))
        return QStringLiteral("use_algebra(\"A_gamma\", gamma=1);\npentarnion p;\nmathdisplay(symcomponents(p));\n");
    if(name==QStringLiteral("symode")||name==QStringLiteral("symjacobian"))
        return QStringLiteral("real t;\nreal x;\nmodel = symode(-2*x,[x],t);\nmathdisplay(model);\nmathdisplay(symjacobian(model));\n");
    return {};
}
QList<CopilotReference> basics(){return {
#include "help_subjects.inc"
#include "help_symbolic_lessons.inc"
#include "help_special_functions.inc"
#include "help_statistics.inc"
#include "help_interpolation.inc"
#include "help_signal_processing.inc"
#include "help_parallel_lessons.inc"
#include "help_pde_optimisation.inc"
#include "help_geometry_meshing.inc"
#include "help_multiphysics_modelling.inc"
#include "help_ode_lessons.inc"
#include "help_workflow_lessons.inc"
 {"PENTA-language","Language Reference","language.txt",QStringLiteral("Getting started\nThe typed .p language provides explicitly ordered algebra, arrays, functions and scientific commands. Choose a command below for its current syntax and description, or read the full language sections indexed from the installed specification.\n\nExample\n```p\nuse_algebra(\"A_gamma\", gamma=1);\npentarnion p = 1 + i + j;\npentarnion q = 1 - i + ell;\ndisplay(\"p + q =\", p + q);\ndisplay(\"p*q =\", p*q);\n```\n\nNotes\nStatements in scripts terminate with semicolons. Source executes only through explicit Run or a submitted Command Window command. Parentheses preserve the multiplication grouping. The displayed examples are text; viewing Help never executes them.")},
 {"PENTA-order","Algebra and multiplication order","language.txt",QStringLiteral("Pentarnion multiplication can be nonassociative. Preserve operand order and parentheses: `(p*q)*r` and `p*(q*r)` can differ. The associator records that difference:\n\n\\[[p,q,r]=(pq)r-p(qr)\\]\n\nA reciprocal is distinct from solving an ordered left or right equation.\n\nSyntax\n```p\nuse_algebra(\"A_gamma\",gamma=1);\n```\nConsult specs/native_algebras_v0_2.txt and the equation-solve specifications for other families and capabilities.")},
 {"PENTA-copilot","Copilot context and reviewed changes","Studio GUI",QStringLiteral("Choose OpenAI, Microsoft Azure OpenAI, Google Gemini, or Anthropic (Claude) in Copilot settings. For Claude, enter your Anthropic workspace API key and a Claude model ID available to your account. Studio uses Anthropic's Messages API and sends the relevant chat history with each request. No provider request happens on startup or when attaching context. Source sharing defaults to None. Preview the outgoing context before Send. Generated .p code is a suggestion: Review, statically Validate and explicitly Apply. Validation does not run calculations or prove numerical/scientific correctness. Source changes invalidate old proposals.")}
};}
class LocalBrowser final:public QTextBrowser {
public:using QTextBrowser::QTextBrowser;
protected:QVariant loadResource(int,const QUrl&)override{return {};}
};
}
#include "help_documentation.inc"
void installDocumentationReferences(QList<CopilotReference> references){std::lock_guard lock(referenceMutex);documentation=std::move(references);}
QList<CopilotReference> HelpDialog::allReferences(){
    static const QList<CopilotReference> builtin=[](){
        auto result=basics();QSet<QString> aliases;
        const auto modellingCommands=QString::fromLatin1(multiphysicsCommands).split(QLatin1Char('|'));
        for(const auto& entry:runtime::help::entries()){
            const auto names=QString::fromUtf8(entry.names.data(),static_cast<qsizetype>(entry.names.size())).split('|',Qt::SkipEmptyParts);
            const auto summary=QString::fromUtf8(entry.summary.data(),static_cast<qsizetype>(entry.summary.size()));
            const auto usage=QString::fromUtf8(entry.usage.data(),static_cast<qsizetype>(entry.usage.size()));
            const auto details=QString::fromUtf8(entry.details.data(),static_cast<qsizetype>(entry.details.size()));
            for(const auto& name:names){
                if(aliases.contains(name))continue;
                aliases.insert(name);
                auto text=summary+QStringLiteral("\n\nSyntax\n```p\n")+usage+QStringLiteral("\n```\n\nDescription\n")+details;
                if(name==QStringLiteral("cadmesh"))
                    text+=QStringLiteral("\n\nSee [curved geometry](penta-help://topic/PENTA-mp-curved) to compare geometric and field order.");
                if(modellingCommands.contains(name)){
                    text+=QStringLiteral("\n\nSee [Multiphysics Modelling](penta-help://topic/PENTA-multiphysics-modelling) for the study workflow. ");
                    if(name==QStringLiteral("mpphysics"))
                        text+=QStringLiteral("Choose a [physics interface](penta-help://topic/PENTA-mp-physics), try [electrostatics](penta-help://topic/PENTA-mp-capacitor) or compare the [two PDE forms](penta-help://topic/PENTA-mp-forms).");
                    else if(name==QStringLiteral("mpforce"))
                        text+=QStringLiteral("Resolve [loads and reactions](penta-help://topic/PENTA-mp-solid-loads) at a named support.");
                    else if(name==QStringLiteral("mpenergy"))
                        text+=QStringLiteral("Compare a [custom strain energy](penta-help://topic/PENTA-mp-energy) with [built-in laws](penta-help://topic/PENTA-mp-hyperelastic).");
                    else if(name==QStringLiteral("mpcoupling"))
                        text+=QStringLiteral("Drive displacement by [thermal expansion](penta-help://topic/PENTA-mp-solid-thermal) or [chemical swelling](penta-help://topic/PENTA-mp-solid-swelling).");
                    else if(name==QStringLiteral("mpslice"))
                        text+=QStringLiteral("Inspect [interior stress and strain](penta-help://topic/PENTA-mp-solid-results) in a 3D solid.");
                    else if(name==QStringLiteral("mpevent"))
                        text+=QStringLiteral("Run a [timed and threshold switch](penta-help://topic/PENTA-mp-events).");
                    else if(name==QStringLiteral("mpsweep"))
                        text+=QStringLiteral("Compare [paired and Cartesian sweeps](penta-help://topic/PENTA-mp-sweep).");
                    else if(name==QStringLiteral("mpsave")||name==QStringLiteral("mpload")||name==QStringLiteral("mpresume"))
                        text+=QStringLiteral("Try [saving and resuming a transient](penta-help://topic/PENTA-mp-restart).");
                    else if(name==QStringLiteral("mpconvergence"))
                        text+=QStringLiteral("Check [mesh convergence](penta-help://topic/PENTA-mp-spatial), [choose indicators](penta-help://topic/PENTA-mp-indicators) or [repeat a transient](penta-help://topic/PENTA-mp-replay). See [hp refinement](penta-help://topic/PENTA-mp-hp) and [goal estimates](penta-help://topic/PENTA-mp-goal).");
                    else if(name==QStringLiteral("mpstudy")||name==QStringLiteral("mpsolve"))
                        text+=QStringLiteral("Choose [adaptive steps](penta-help://topic/PENTA-mp-adaptive), [initialise algebraic fields](penta-help://topic/PENTA-mp-initialisation) or [start from equilibrium](penta-help://topic/PENTA-mp-sequence). To check spatial accuracy, [refine a mesh locally](penta-help://topic/PENTA-mp-refinement). See [quadratic elements](penta-help://topic/PENTA-mp-orders), [mixed orders](penta-help://topic/PENTA-mp-mixed), [quadrature](penta-help://topic/PENTA-mp-quadrature) and [refinement during a transient](penta-help://topic/PENTA-mp-remesh).");
                    else if(name==QStringLiteral("mpplot"))
                        text+=QStringLiteral("Plot [spatial results](penta-help://topic/PENTA-mp-results), [adaptive step diagnostics](penta-help://topic/PENTA-mp-diagnostics), [mesh convergence](penta-help://topic/PENTA-mp-spatial) or [cell indicators](penta-help://topic/PENTA-mp-refinement).");
                    else if(name==QStringLiteral("mpreaction"))
                        text+=QStringLiteral("Run a [shared reaction](penta-help://topic/PENTA-mp-chemistry) or add [species transport](penta-help://topic/PENTA-mp-species).");
                    else if(name==QStringLiteral("mptransfer"))
                        text+=QStringLiteral("Compare [two-sided transfer](penta-help://topic/PENTA-mp-transfers), [membrane storage](penta-help://topic/PENTA-mp-internal) and [algebra coordinates](penta-help://topic/PENTA-mp-algebra).");
                    else if(name==QStringLiteral("mpkinetics"))
                        text+=QStringLiteral("Run [local ODEs and algebraic constraints](penta-help://topic/PENTA-mp-kinetics) and try a [voltage-gated membrane](penta-help://topic/PENTA-mp-gating).");
                    else if(name==QStringLiteral("mpparameter")||name==QStringLiteral("mpboundary"))
                        text+=QStringLiteral("Use a [time-dependent boundary condition](penta-help://topic/PENTA-mp-loads) or check a [steady heat flux](penta-help://topic/PENTA-mp-heat).");
                    else if(name==QStringLiteral("mpintegrate")||name==QStringLiteral("mpaverage")||
                            name==QStringLiteral("mptrace")||name==QStringLiteral("mpjump")||
                            name==QStringLiteral("mpflux")||name==QStringLiteral("mpbalance")||name==QStringLiteral("mpprobe"))
                        text+=QStringLiteral("See [fields, traces and conservation](penta-help://topic/PENTA-mp-probes) for a complete study.");
                    else if(name==QStringLiteral("mpexchange"))
                        text+=QStringLiteral("Check [membrane exchange](penta-help://topic/PENTA-mp-exchange) and [surface diffusion](penta-help://topic/PENTA-mp-surface).");
                    else if(name==QStringLiteral("mpequation"))
                        text+=QStringLiteral("Try [nonlinear diffusion](penta-help://topic/PENTA-mp-equations) or [two reacting fields](penta-help://topic/PENTA-mp-reactions).");
                    else if(name==QStringLiteral("mpcouple")||name==QStringLiteral("mpresult")||
                            name==QStringLiteral("mpproperty"))
                        text+=QStringLiteral("Run [spatial Joule heating](penta-help://topic/PENTA-mp-joule), then add [temperature feedback](penta-help://topic/PENTA-mp-feedback) or [contact losses](penta-help://topic/PENTA-mp-contact-power).");
                    else
                        text+=QStringLiteral("Run the [multilayer slab](penta-help://topic/PENTA-mp-slab) to check a complete solution.");
                    if(name==QStringLiteral("mpphysics")||name==QStringLiteral("mpstudy")||name==QStringLiteral("mpsolve"))
                        text+=QStringLiteral(" Try [solid mechanics](penta-help://topic/PENTA-mp-solid) with [mixed pressure](penta-help://topic/PENTA-mp-solid-mixed) or [finite strain](penta-help://topic/PENTA-mp-hyperelastic).");
                    if(name==QStringLiteral("mpmaterial"))
                        text+=QStringLiteral(" Assign [elastic constants](penta-help://topic/PENTA-mp-solid-materials) on bonded regions.");
                    if(name==QStringLiteral("mpboundary"))
                        text+=QStringLiteral(" For solids see [supports and loads](penta-help://topic/PENTA-mp-solid-loads).");
                    if(name==QStringLiteral("mpplot")||name==QStringLiteral("mpprobe"))
                        text+=QStringLiteral(" Inspect [stress and strain](penta-help://topic/PENTA-mp-solid-results) or [animate a deformation](penta-help://topic/PENTA-mp-solid-movie).");
                    if(name==QStringLiteral("mpphysics")||name==QStringLiteral("mpstudy")||name==QStringLiteral("mpsolve"))
                        text+=QStringLiteral(" Solve [creeping flow](penta-help://topic/PENTA-mp-flow) or [laminar flow](penta-help://topic/PENTA-mp-flow-laminar).");
                    if(name==QStringLiteral("mpboundary")||name==QStringLiteral("mpmaterial"))
                        text+=QStringLiteral(" Set [fluid boundaries](penta-help://topic/PENTA-mp-flow-bc) and choose [viscosity](penta-help://topic/PENTA-mp-flow-materials).");
                    if(name==QStringLiteral("mpcoupling")||name==QStringLiteral("mpresult"))
                        text+=QStringLiteral(" Try [species transport](penta-help://topic/PENTA-mp-flow-transport), [buoyancy](penta-help://topic/PENTA-mp-flow-heat) or [fluid loads](penta-help://topic/PENTA-mp-flow-solid).");
                    if(name==QStringLiteral("mpunknown")||name==QStringLiteral("mpweak")||name==QStringLiteral("mpessential"))
                        text+=QStringLiteral(" See [weak equations](penta-help://topic/PENTA-mp-weak), [global constraints](penta-help://topic/PENTA-mp-global), [surface fields](penta-help://topic/PENTA-mp-weak-surface) and [membrane DAEs](penta-help://topic/PENTA-mp-weak-dae).");
                    if(name==QStringLiteral("mpions"))
                        text+=QStringLiteral(" See [ionic flux and electrodes](penta-help://topic/PENTA-mp-ions) and [charged layers](penta-help://topic/PENTA-mp-pnp).");
                    if(name==QStringLiteral("mpmembrane"))
                        text+=QStringLiteral(" See [capacitive patches](penta-help://topic/PENTA-mp-patches) and [active channels](penta-help://topic/PENTA-mp-channels).");
                    if(name==QStringLiteral("mpcell"))
                        text+=QStringLiteral(" See [compartments](penta-help://topic/PENTA-mp-compartments), [electroneutral transport](penta-help://topic/PENTA-mp-cell-electric), [resolved ions](penta-help://topic/PENTA-mp-pnp), [swelling](penta-help://topic/PENTA-mp-cell-swelling) and [native channel kinetics](penta-help://topic/PENTA-mp-cell-host).");
                    if(name==QStringLiteral("mpweaksolve"))
                        text+=QStringLiteral(" See [solver choices](penta-help://topic/PENTA-mp-weak-solvers) and [load continuation](penta-help://topic/PENTA-mp-weak-continuation).");
                    if(name==QStringLiteral("mplink")||name==QStringLiteral("mplaw")||name==QStringLiteral("mpweakproduct"))
                        text+=QStringLiteral(" See [mesh transfer](penta-help://topic/PENTA-mp-weak-links), [material laws](penta-help://topic/PENTA-mp-weak-materials) and [ordered products](penta-help://topic/PENTA-mp-weak-product).");
                    if(name==QStringLiteral("mpmodel"))
                        text+=QStringLiteral(" Use [Model Builder](penta-help://topic/PENTA-mp-builder) to [edit a model in the tree or as source](penta-help://topic/PENTA-mp-builder-source).");
                    if(name==QStringLiteral("mpselect"))
                        text+=QStringLiteral(" See [mesh picking and selections](penta-help://topic/PENTA-mp-builder-mesh).");
                    if(name==QStringLiteral("mpmaterial")||name==QStringLiteral("mpstudy"))
                        text+=QStringLiteral(" See [assigning physics in Model Builder](penta-help://topic/PENTA-mp-builder-physics).");
                    if(name==QStringLiteral("mpplot"))
                        text+=QStringLiteral(" See [comparing and exporting results](penta-help://topic/PENTA-mp-builder-results).");
                    if(name==QStringLiteral("mpverify")||name==QStringLiteral("mporder"))
                        text+=QStringLiteral(" See [verification and sensitivity](penta-help://topic/PENTA-mp-weak-verify).");
                    if(name==QStringLiteral("mpmotion")||name==QStringLiteral("mpmovingtransport"))
                        text+=QStringLiteral(" See [mesh motion](penta-help://topic/PENTA-mp-moving-mesh) and [moving transport](penta-help://topic/PENTA-mp-moving-transport).");
                    if(name==QStringLiteral("mpdynamics"))
                        text+=QStringLiteral(" Explore [transient dynamics](penta-help://topic/PENTA-mp-dynamics) and [frequency response](penta-help://topic/PENTA-mp-vibration).");
                    if(name==QStringLiteral("mpale")||name==QStringLiteral("mpfsi")||name==QStringLiteral("mpfsibenchmark"))
                        text+=QStringLiteral(" See [moving fluid domains](penta-help://topic/PENTA-mp-ale), [two-way coupling](penta-help://topic/PENTA-mp-fsi) and [beam benchmarks](penta-help://topic/PENTA-mp-benchmark).");
                    if(name==QStringLiteral("mpframe")||name==QStringLiteral("mpresume")||name==QStringLiteral("mpplot"))
                        text+=QStringLiteral(" Review [motion frames and restart](penta-help://topic/PENTA-mp-motion-results).");
                    if(name==QStringLiteral("mpflowrate")||name==QStringLiteral("mpforce"))
                        text+=QStringLiteral(" Check [fluid rates and forces](penta-help://topic/PENTA-mp-flow-force).");
                    if(name==QStringLiteral("mpframe")||name==QStringLiteral("mppathline"))
                        text+=QStringLiteral(" Inspect [transient flow](penta-help://topic/PENTA-mp-flow-time).");
                    if(name==QStringLiteral("mpstreamline")||name==QStringLiteral("mppathline")||name==QStringLiteral("mpplot"))
                        text+=QStringLiteral(" Draw [streamlines and particle paths](penta-help://topic/PENTA-mp-flow-paths).");
                    if(name==QStringLiteral("mpfield")||name==QStringLiteral("mpstudy")||name==QStringLiteral("mpinterface"))
                        text+=QStringLiteral(" Compare [separate domains](penta-help://topic/PENTA-mp-domains) and [interface fields](penta-help://topic/PENTA-mp-internal).");
                    if(name==QStringLiteral("mpfield")||name==QStringLiteral("mpstudy")||
                       name==QStringLiteral("mpsolve")||name==QStringLiteral("mpresult")||name==QStringLiteral("mpplot"))
                        text+=QStringLiteral(" See [transient heat](penta-help://topic/PENTA-mp-transient-heat) for capacity and [transient reaction](penta-help://topic/PENTA-mp-transient-reaction) for saved frames.");
                }
                if(name==QStringLiteral("odesolve"))
                    text+=QStringLiteral("\n\nThe example below starts the Pentarnion state at 1+i and lets both coefficients decay at rate 0.5. The figure shows the scalar component, which starts at 1 and ends near 0.367879 at t=2. Read [Solve A First Initial-Value Problem](penta-help://topic/PENTA-ode-first-solve) for the state and parameter declarations, or [Choose A Method and Tolerances](penta-help://topic/PENTA-ode-methods) to choose solver settings.");
                const auto example=commandExample(name);if(!example.isEmpty())text+=QStringLiteral("\n\nExample\n```p\n")+example+QStringLiteral("```\n");
                text+=QStringLiteral("\n\nSee also\nRelated command names: ")+names.join(QStringLiteral(", "))+QStringLiteral(". Search the Language Reference for the complete grammar and typed argument rules.");
                result.append({QStringLiteral("PENTA-command-")+name,name,QStringLiteral("Current command catalogue · ")+names.join(QStringLiteral(", ")),text});
            }
        }return result;
    }();
    auto result=builtin;std::lock_guard lock(referenceMutex);result.append(documentation);return result;
}
QList<HelpSearchResult> HelpDialog::searchReferences(const QString& raw,int maximum){
    auto query=normalized(raw.left(256));
    if(query==QStringLiteral("ode toolbox"))query=QStringLiteral("ordinary differential equations");
    else if(query==QStringLiteral("pde toolbox"))query=QStringLiteral("partial differential equations");
    else if(query==QStringLiteral("special functions toolbox"))query=QStringLiteral("special functions");
    else if(query==QStringLiteral("statistics toolbox")||query==QStringLiteral("statistical toolbox")||
            query==QStringLiteral("statistics and probability"))query=QStringLiteral("statistics");
    else if(query==QStringLiteral("interpolation toolbox")||query==QStringLiteral("approximation toolbox")||
            query==QStringLiteral("interpolation"))query=QStringLiteral("interpolation and approximation");
    else if(query==QStringLiteral("geometry and meshing toolbox")||query==QStringLiteral("geometry toolbox")||
            query==QStringLiteral("meshing toolbox")||query==QStringLiteral("cad")||
            query==QStringLiteral("opencascade")||query==QStringLiteral("gmsh")||
            query==QStringLiteral("geometry examples")||query==QStringLiteral("cad examples")||
            query==QStringLiteral("geometry and meshing examples")||query==QStringLiteral("cad gallery"))
        query=QStringLiteral("geometry and meshing");
    else if(query==QStringLiteral("multiphysics")||query==QStringLiteral("multiphysics toolbox")||
            query==QStringLiteral("multiphysics modelling toolbox")||query==QStringLiteral("multiphysics modeling toolbox")||
            query==QStringLiteral("multiphysics modeling")||query==QStringLiteral("multiphysics examples"))
        query=QStringLiteral("multiphysics modelling");
    else if(query==QStringLiteral("signal processing toolbox")||query==QStringLiteral("signal toolbox")||
            query==QStringLiteral("digital signal processing")||query==QStringLiteral("dsp"))
        query=QStringLiteral("signal processing");
    else if(query==QStringLiteral("optimisation toolbox")||query==QStringLiteral("optimization toolbox"))
        query=QStringLiteral("optimisation");
    auto tokens=query.split(QLatin1Char(' '),Qt::SkipEmptyParts);
    const QSet<QString> stop={QStringLiteral("a"),QStringLiteral("an"),QStringLiteral("the"),QStringLiteral("and"),QStringLiteral("or"),QStringLiteral("of"),QStringLiteral("for"),QStringLiteral("to"),QStringLiteral("in"),QStringLiteral("is"),QStringLiteral("are"),QStringLiteral("can"),QStringLiteral("how"),QStringLiteral("what"),QStringLiteral("does"),QStringLiteral("do"),QStringLiteral("with"),QStringLiteral("please"),QStringLiteral("me"),QStringLiteral("about")};
    for(int index=tokens.size()-1;index>=0;--index)if(stop.contains(tokens[index]))tokens.removeAt(index);
    // Distinguish an exact project folder from words in a related study.
    // A search for branched-cell also matches "cellular" and "branched".
    const auto folder=QString(query).replace(QLatin1Char(' '),QLatin1Char('-'));
    const auto projectPath=QStringLiteral("/%1/%1.p)").arg(folder);
    QList<HelpSearchResult> result;
    for(const auto& ref:allReferences()){
        const auto title=normalized(ref.title),body=normalized(ref.text),location=normalized(ref.location);int score=0;bool matched=true;
        for(const auto& token:tokens){if(title.contains(token))score+=40;else if(location.contains(token))score+=15;else if(body.contains(token))score+=4;else {matched=false;break;}}
        if(!matched)continue;
        if(!query.isEmpty()&&title==query)score+=10000;
        else if(!query.isEmpty()&&title.contains(query))score+=50;
        // Prefer the phrase "heat sink" over an article that mentions
        // heat and a distributed sink in separate parts of the text.
        else if(tokens.size()>1&&body.contains(query))score+=5;
        if(tokens.size()>1 && ref.text.contains(projectPath,Qt::CaseInsensitive))score+=250;
        int position=0;if(!tokens.isEmpty()){const int at=ref.text.indexOf(tokens.front(),0,Qt::CaseInsensitive);if(at>40)position=at-40;}
        auto snippet=ref.text.mid(position,220).simplified();if(position)snippet.prepend(QStringLiteral("…"));result.append({ref,snippet,score});
    }
    std::stable_sort(result.begin(),result.end(),[](const auto& a,const auto& b){return a.score!=b.score?a.score>b.score:a.reference.title.localeAwareCompare(b.reference.title)<0;});
    if(result.size()>std::clamp(maximum,1,1024))result=result.mid(0,std::clamp(maximum,1,1024));
    return result;
}
HelpDialog::HelpDialog(QWidget* parent):QDialog(parent){
    auto reading=QFontDatabase::systemFont(QFontDatabase::GeneralFont);const auto families=QFontDatabase::families();
    for(const auto* family:{"Segoe UI","Noto Sans","DejaVu Sans","Arial"})if(families.contains(QString::fromLatin1(family),Qt::CaseInsensitive)){reading.setFamily(QString::fromLatin1(family));break;}
    reading.setStyleHint(QFont::SansSerif);reading.setStretch(QFont::Unstretched);reading.setWeight(QFont::Normal);reading.setPointSizeF(10);setFont(reading);
    setObjectName(QStringLiteral("pentarnionHelpDialog"));setWindowTitle(QStringLiteral("Pentarnion Help"));setAttribute(Qt::WA_DeleteOnClose,false);setWindowFlag(Qt::WindowContextHelpButtonHint,false);setModal(false);resize(1080,710);setMinimumSize(660,420);
    auto* layout=new QVBoxLayout(this);layout->setContentsMargins(8,8,8,8);layout->setSpacing(6);
    auto* toolbar=new QToolBar(this);toolbar->setObjectName(QStringLiteral("helpNavigation"));toolbar->setIconSize({16,16});toolbar->setToolButtonStyle(Qt::ToolButtonIconOnly);toolbar->setMovable(false);toolbar->setFloatable(false);
    back_=toolbar->addAction(style()->standardIcon(QStyle::SP_ArrowBack),tr("Back"),this,[this]{navigate(-1);});back_->setObjectName(QStringLiteral("helpBack"));
    forward_=toolbar->addAction(style()->standardIcon(QStyle::SP_ArrowForward),tr("Forward"),this,[this]{navigate(1);});forward_->setObjectName(QStringLiteral("helpForward"));
    toolbar->addAction(style()->standardIcon(QStyle::SP_DirHomeIcon),tr("Help home"),this,[this]{openTopic(QStringLiteral("PENTA-home"));});
    toolbar->addSeparator();query_=new QLineEdit(this);query_->setObjectName(QStringLiteral("helpTopicSearch"));query_->setPlaceholderText(tr("Search commands, language, examples and guides"));query_->setAccessibleName(tr("Search local documentation"));query_->setMaxLength(256);query_->setClearButtonEnabled(true);query_->setMinimumWidth(250);query_->setStyleSheet(QStringLiteral("QLineEdit {background:white;color:#203b4e;border:1px solid #b5c7d5;padding:4px;}QLineEdit:focus {border-color:#168a9f;}"));toolbar->addWidget(query_);
    category_=new QComboBox(toolbar);category_->setObjectName(QStringLiteral("helpCategory"));category_->addItems({tr("All topics"),tr("Command reference"),tr("Language sections"),tr("Examples"),tr("Guides and contracts")});toolbar->addWidget(category_);
    auto* language=toolbar->addAction(style()->standardIcon(QStyle::SP_FileDialogDetailedView),tr("Language Reference"),this,[this]{openLanguageReference();});language->setObjectName(QStringLiteral("helpLanguageContents"));
    auto* details=toolbar->addAction(style()->standardIcon(QStyle::SP_FileDialogInfoView),tr("Reference details"));details->setCheckable(true);details->setObjectName(QStringLiteral("helpReferenceDetails"));layout->addWidget(toolbar);
    summary_=new QLabel(this);summary_->setObjectName(QStringLiteral("helpSummary"));summary_->setStyleSheet(QStringLiteral("color:#60778a;"));layout->addWidget(summary_);
    auto* split=new QSplitter(Qt::Horizontal,this);split->setObjectName(QStringLiteral("helpSplitter"));split->setChildrenCollapsible(false);
    sidebar_=new QTabWidget(split);
    sidebar_->setObjectName(QStringLiteral("helpSidebarTabs"));
    sidebar_->setMinimumWidth(230);
    contents_=new QTreeWidget(sidebar_);
    contents_->setObjectName(QStringLiteral("helpContentsTree"));
    contents_->setAccessibleName(tr("Documentation contents"));
    contents_->setHeaderHidden(true);
    contents_->setIndentation(15);
    contents_->setUniformRowHeights(true);
    contents_->setTextElideMode(Qt::ElideRight);
    contents_->setStyleSheet(QStringLiteral("QTreeWidget {background:white;border:1px solid #d5dee6;}QTreeWidget::item {padding:4px 3px;}QTreeWidget::item:selected {background:#e5f1fb;color:#1d547b;}"));
    sidebar_->addTab(contents_,tr("Contents"));
    topics_=new QListWidget(sidebar_);topics_->setObjectName(QStringLiteral("helpTopicList"));topics_->setWordWrap(false);topics_->setSpacing(0);topics_->setUniformItemSizes(true);topics_->setTextElideMode(Qt::ElideRight);topics_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);topics_->setStyleSheet(QStringLiteral("QListWidget {border:1px solid #d5dee6;background:white;}QListWidget::item {padding:5px 7px;border-bottom:1px solid #edf1f4;}QListWidget::item:selected {background:#e5f1fb;color:#1d547b;}"));
    sidebar_->addTab(topics_,tr("Search Results"));
    article_=new HelpArticleBrowser(split);article_->setObjectName(QStringLiteral("helpArticle"));article_->setFont(reading);article_->document()->setDefaultFont(reading);article_->setStyleSheet(QStringLiteral("QTextBrowser {background:white;border:1px solid #d5dee6;}"));split->setSizes({315,745});layout->addWidget(split,1);
    provenance_=new QLabel(this);provenance_->setObjectName(QStringLiteral("helpProvenance"));provenance_->setTextFormat(Qt::PlainText);provenance_->setWordWrap(true);provenance_->setTextInteractionFlags(Qt::TextSelectableByMouse);provenance_->setStyleSheet(QStringLiteral("color:#60778a;font-size:11px;"));provenance_->hide();layout->addWidget(provenance_);
    searchTimer_=new QTimer(this);searchTimer_->setSingleShot(true);searchTimer_->setInterval(140);
    const auto searchNow=[this](bool remember){
        const bool hasQuery=!query_->text().trimmed().isEmpty();
        setSearchView(hasQuery);
        if(!hasQuery){display(QStringLiteral("PENTA-home"),remember);return;}
        populate(query_->text());
        if(topics_->count())display(topics_->item(0)->data(Qt::UserRole).toString(),remember);
    };
    connect(query_,&QLineEdit::textEdited,searchTimer_,qOverload<>(&QTimer::start));
    connect(searchTimer_,&QTimer::timeout,this,[searchNow]{searchNow(true);});
    connect(query_,&QLineEdit::returnPressed,this,[this,searchNow]{searchTimer_->stop();searchNow(true);});
    connect(category_,&QComboBox::currentIndexChanged,this,[this]{
        if(sidebar_->currentIndex()!=1)return;
        populate(query_->text());
        if(topics_->count())display(topics_->item(0)->data(Qt::UserRole).toString(),false);
    });
    connect(sidebar_,&QTabWidget::currentChanged,this,[this](int index){
        setSearchView(index==1);
        if(index==1)populate(query_->text());
    });
    connect(contents_,&QTreeWidget::currentItemChanged,this,[this](QTreeWidgetItem* current){
        if(!current)return;
        const auto id=current->data(0,Qt::UserRole).toString();
        if(!id.isEmpty())display(id);
    });
    connect(topics_,&QListWidget::currentItemChanged,this,[this](QListWidgetItem* current){if(current)display(current->data(Qt::UserRole).toString());});
    connect(details,&QAction::toggled,provenance_,&QWidget::setVisible);
    connect(article_,&QTextBrowser::anchorClicked,this,[this](const QUrl& url){
        if(url.scheme()!=QStringLiteral("penta-help"))return;
        if(url.host()==QStringLiteral("topic"))display(url.path().mid(1));
        else if(url.host()==QStringLiteral("worksheet")){
            const auto path=url.path().mid(1);
            for(const auto& reference:allReferences()){
                if(reference.title==QStringLiteral("Example: ")+path&&path.endsWith(QStringLiteral(".pw"))){
                    emit worksheetExampleRequested(path);
                    break;
                }
            }
        }
    });
    populateContents();setSearchView(false);display(QStringLiteral("PENTA-home"));
}

void HelpDialog::setSearchView(bool results) {
    const QSignalBlocker guard(sidebar_);
    sidebar_->setCurrentIndex(results ? 1 : 0);
    category_->setEnabled(results);
    if (!results) summary_->setText(tr("Browse by subject · Available offline"));
}

void HelpDialog::populateContents() {
    const auto catalogue = allReferences();
    QHash<QString, QString> titles;
    for (const auto& ref : catalogue) titles.insert(ref.id, ref.title);
    const auto addTopic = [&](QTreeWidgetItem* parent, const QString& id) {
        auto* item = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(contents_);
        item->setText(0, titles.value(id));
        item->setData(0, Qt::UserRole, id);
        contentsById_.insert(id, item);
        return item;
    };
    addTopic(nullptr, QStringLiteral("PENTA-home"))->setText(0, tr("Documentation Home"));
    for (const auto& group : helpGroups) {
        auto* branch = new QTreeWidgetItem(contents_);
        branch->setText(0, QString::fromUtf8(group.title));
        const auto hub = QString::fromUtf8(group.topics.front());
        const bool hasLandingPage = hub == QStringLiteral("PENTA-research") || hub == QStringLiteral("PENTA-core-programming");
        if (hasLandingPage) {
            branch->setData(0, Qt::UserRole, hub);
            contentsById_.insert(hub, branch);
        }
        for (const auto* topic : group.topics.subspan(hasLandingPage ? 1 : 0)) {
            const auto id = QString::fromUtf8(topic);
            auto* item = addTopic(branch, id);
            if (const auto* children = helpChildren(id)) {
                for (const auto* child : children->topics) {
                    const auto childId = QString::fromLatin1(child);
                    if (titles.contains(childId)) addTopic(item, childId);
                }
            }
        }
    }

    exampleRoot_ = new QTreeWidgetItem(contents_);
    exampleRoot_->setText(0, tr("Examples"));
    populateExamples(catalogue);

    auto* commands = new QTreeWidgetItem(contents_);
    commands->setText(0, tr("Command Reference"));
    commands->setData(0, Qt::UserRole, QStringLiteral("PENTA-language"));
    QHash<QString, QTreeWidgetItem*> branchesByPrimary;
    for (const auto& group : helpCommandGroups) {
        auto* branch = new QTreeWidgetItem(commands);
        branch->setText(0, QString::fromUtf8(group.title));
        branch->setToolTip(0, branch->text(0));
        for (const auto& primary : QString::fromUtf8(group.primaryNames).split(QLatin1Char('|')))
            branchesByPrimary.insert(primary, branch);
    }

    QHash<QString, QTreeWidgetItem*> branchesByAlias;
    for (const auto& command : runtime::help::entries()) {
        const auto aliases = QString::fromUtf8(command.names.data(), command.names.size());
        auto* branch = branchesByPrimary.value(commandPrimaryName(aliases), commands);
        for (const auto& alias : aliases.split(QLatin1Char('|'))) {
            if (!branchesByAlias.contains(alias)) branchesByAlias.insert(alias, branch);
        }
    }
    for (const auto& ref : catalogue) {
        if (!ref.id.startsWith(QStringLiteral("PENTA-command-"))) continue;
        addTopic(branchesByAlias.value(ref.title, commands), ref.id);
    }
    for (int index = 0; index < commands->childCount(); ++index)
        commands->child(index)->sortChildren(0, Qt::AscendingOrder);
}

void HelpDialog::populateExamples(const QList<CopilotReference>& catalogue) {
    const QSignalBlocker guard(contents_);
    for (const auto& id : std::as_const(exampleTopicIds_)) contentsById_.remove(id);
    exampleTopicIds_.clear();
    const auto retired = exampleRoot_->takeChildren();
    for (auto* item : retired) delete item;

    QHash<QString, QTreeWidgetItem*> folders;
    const auto exampleTitle = QStringLiteral("Example: examples/");
    for (const auto& ref : catalogue) {
        if (!ref.title.startsWith(exampleTitle)) continue;
        const auto relative = ref.title.mid(exampleTitle.size());
        auto segments = relative.split(QLatin1Char('/'));
        const auto filename = segments.takeLast();
        auto* parent = exampleRoot_;
        QString folderPath;
        for (const auto& segment : segments) {
            const bool firstSegment = folderPath.isEmpty();
            folderPath += QLatin1Char('/') + segment;
            auto* folder = folders.value(folderPath);
            if (!folder) {
                folder = new QTreeWidgetItem(parent);
                if (firstSegment && !ref.exampleCategoryTitle.isEmpty()) {
                    folder->setText(0, ref.exampleCategoryTitle);
                } else {
                    auto words = segment.split(QLatin1Char('-'));
                    for (auto& word : words) if (!word.isEmpty()) word[0] = word.at(0).toUpper();
                    folder->setText(0, words.join(QLatin1Char(' ')));
                }
                folders.insert(folderPath, folder);
            }
            parent = folder;
        }
        auto* item = new QTreeWidgetItem(parent);
        item->setText(0, filename);
        item->setToolTip(0, QStringLiteral("examples/") + relative);
        item->setData(0, Qt::UserRole, ref.id);
        contentsById_.insert(ref.id, item);
        exampleTopicIds_.append(ref.id);
    }
    for (auto* folder : std::as_const(folders)) folder->sortChildren(0, Qt::AscendingOrder);
    exampleRoot_->sortChildren(0, Qt::AscendingOrder);
}

void HelpDialog::populate(const QString& query){
    const QSignalBlocker guard(topics_);topics_->clear();const int category=category_->currentIndex();
    for(const auto& match:searchReferences(query,1024)){
        const auto& ref=match.reference;
        if(category==1&&!ref.id.startsWith(QStringLiteral("PENTA-command-")))continue;
        if(category==2&&!ref.location.startsWith(QStringLiteral("language.txt:"))&&ref.id!=QStringLiteral("PENTA-language"))continue;
        if(category==3&&!ref.title.startsWith(QStringLiteral("Example: ")))continue;
        if(category==4&&(ref.id.startsWith(QStringLiteral("PENTA-command-"))||ref.title.startsWith(QStringLiteral("Example: "))||ref.location.startsWith(QStringLiteral("language.txt:"))))continue;
        const auto title=ref.title.simplified().left(240),snippet=match.snippet.simplified().left(180);
        auto* item=new QListWidgetItem(title+QLatin1Char('\n')+snippet,topics_);item->setData(Qt::UserRole,ref.id);item->setToolTip(title+QLatin1Char('\n')+snippet);
        // The standard delegate elides each plain-text line. Fixed two-line
        // rows keep long specification/example titles from stretching the list.
        item->setSizeHint(QSize(120,topics_->fontMetrics().lineSpacing()*2+14));
        if(topics_->count()>=512)break;
    }
    summary_->setText(query.trimmed().isEmpty()?tr("%1 local topics · Available offline").arg(topics_->count()):tr("%1 topics for “%2” · Available offline").arg(topics_->count()).arg(query));
    if(!topics_->count()){
        article_->showReference({QStringLiteral("PENTA-no-matches"),tr("No matching help topics"),tr("Local Help"),tr("Try a command such as `odesolve`, `plot3`, `sin` or `matrix`. Select All topics to search the complete catalogue. Local Help does not send a Copilot request.")},allReferences());
        currentTopic_.clear();
    }
}
void HelpDialog::search(const QString& query){
    searchTimer_->stop();
    {const QSignalBlocker guard(query_);query_->setText(query.left(256));}
    {const QSignalBlocker guard(category_);category_->setCurrentIndex(0);}
    const bool results=!query.trimmed().isEmpty();
    setSearchView(results);
    if(!results)display(QStringLiteral("PENTA-home"));
    else {
        populate(query_->text());
        if(topics_->count())display(topics_->item(0)->data(Qt::UserRole).toString());
    }
    show();raise();activateWindow();
}
void HelpDialog::openTopic(const QString& id) {
    if (!isVisible() && id == QStringLiteral("PENTA-home"))
        contents_->collapseAll();
    setSearchView(false);
    display(id);
    show();
    raise();
    activateWindow();
}
void HelpDialog::refreshIndex(){
    const auto current=currentTopic_;
    populateExamples(allReferences());
    if(sidebar_->currentIndex()==1){
        populate(query_->text());
        if(current.isEmpty()&&topics_->count())display(topics_->item(0)->data(Qt::UserRole).toString(),false);
        else if(!current.isEmpty())display(current,false);
    }else display(current.isEmpty()?QStringLiteral("PENTA-home"):current,false);
}
void HelpDialog::display(const QString& id,bool remember){
    const auto catalogue=allReferences();CopilotReference found;for(const auto& ref:catalogue)if(ref.id==id){found=ref;break;}if(found.id.isEmpty())return;
    currentTopic_=id;article_->showReference(found,catalogue);provenance_->setText(tr("Local Pentarnion reference · %1\nSource: %2").arg(id,found.location));
    {QSignalBlocker guard(topics_);for(int i=0;i<topics_->count();++i)if(topics_->item(i)->data(Qt::UserRole).toString()==id){topics_->setCurrentRow(i);break;}}
    if (auto* item = contentsById_.value(id)) {
        const QSignalBlocker guard(contents_);
        if (sidebar_->currentWidget() == contents_)
            for (auto* parent = item->parent(); parent; parent = parent->parent())
                parent->setExpanded(true);
        contents_->setCurrentItem(item);
        if (contents_->isVisible()) contents_->scrollToItem(item);
    }
    if(remember&&(historyIndex_<0||history_.value(historyIndex_)!=id)){while(history_.size()>historyIndex_+1)history_.removeLast();history_.append(id);if(history_.size()>128)history_.removeFirst();historyIndex_=history_.size()-1;}
    back_->setEnabled(historyIndex_>0);forward_->setEnabled(historyIndex_>=0&&historyIndex_+1<history_.size());
}
void HelpDialog::navigate(int delta){const int next=historyIndex_+delta;if(next<0||next>=history_.size())return;historyIndex_=next;display(history_[next],false);}
}
