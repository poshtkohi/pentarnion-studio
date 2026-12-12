#include "plotting/movie_recording.hpp"
#include "runtime/interpreter.hpp"
#include "runtime/interactive_toolbox.hpp"

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace {
using namespace penta::runtime;

void expect(bool condition, std::string_view message) {
    if (!condition) throw std::runtime_error(std::string(message));
}

void check(const ExecutionResult& result) {
    for (const auto* diagnostics : {&result.analysis.diagnostics, &result.runtimeDiagnostics})
        for (const auto& item : *diagnostics)
            if (item.severity == penta::language::Severity::Error)
                throw std::runtime_error(item.code + " " + item.message);
    expect(result.ok(), "Execution returned a failure.");
}

const UiPanelSnapshot& solePanel(const ExecutionResult& result) {
    expect(result.uiPanels.has_value() && result.uiPanels->size() == 1, "Expected one live panel.");
    return result.uiPanels->front();
}

const UiControlSpec& control(const UiPanelSnapshot& panel, std::string_view key) {
    const auto found = std::find_if(panel.controls.begin(), panel.controls.end(),
        [&](const UiControlSpec& item) { return item.key == key; });
    expect(found != panel.controls.end(), "Expected control snapshot.");
    return *found;
}

constexpr const char* setup = R"(
function void draw(integer n, real gain, integer clicks) {
    if (n == 7) { error("Intentional bad setting"); }
    display("draw",n,gain,clicks);
    figure(41);
    plot([1,2],[gain,n]);
}
function void select_word(string word) { display("chosen",word); }
integer n=3;
integer clicks=0;
real gain=0;
boolean overlay=false;
string word="left";
figure(41);
record p=uipanel("demo",41,options(persist=true));
uislider(p,"n",n,options(min=1,max=9,step=2,update="run"));
uislider(p,"gain",gain,options(min=0,max=1,step=0.25,update="drag"));
uicheckbox(p,"overlay",overlay,options());
uidropdown(p,"word",word,options(left="left",right="right"),options());
uibutton(p,"clicks",clicks,options());
uibutton(p,"apply",options(role="run"));
uion(p,@draw);
uion(p,"word",@select_word);
uishow(p);
)";

void capabilities() {
    const auto result = execute(R"(
        record caps=uicapabilities();
        assert(caps.player==false && caps.inline_controls==false);
        assert(!caps.mp4 || caps.available);
        assert(caps.available==caps.avi && caps.available==caps.png);
    )");
    check(result);
}

void trajectoryMovies() {
    using penta::plotting::MovieClip;
    using penta::plotting::NativePanel;
    using Point = std::array<double,3>;

    InterpreterSession session;
    ExecutionOptions options;
    options.uiGuiHost=true;
    const auto initial=session.runFile(R"p(
        record caps=uicapabilities();
        assert(caps.available && caps.player && caps.trajectory_movies);
        figure(32); plot3([0,1],[0,1],[0,1]);
        plotstyle(options(colors=[0.10,0.30,0.75;0.75,0.30,0.10]));
        matrix timestamps=[2;4;10];
        matrix positions=[0,0,0,10,1,2;2,4,0,8,2,4;20,4,12,-10,8,22];
        matrix reference=[0,1,0,10,2,2;20,5,12,-10,9,22];
        record film=moviecreate(32,options(times=timestamps,tracks=positions,
            reference_tracks=reference,fps=12,duration_seconds=500,trail_time=3));
        record state=movieinfo(film);
        assert(state.frames==6000 && state.duration_seconds==500 && state.display_time==0);
        movieplay(film);
    )p",{},options);
    check(initial);

    const auto played=[](const ExecutionResult& result) {
        const auto action=std::ranges::find_if(result.figureActions,[](const FigureAction& value) {
            return value.kind==FigureActionKind::ShowMovie;
        });
        expect(action!=result.figureActions.end()&&action->movie,"Movie playback must publish the runtime-generated clip.");
        return action->movie;
    };
    const auto samePoint=[](const Point& a,const Point& b) {
        for(std::size_t i=0;i<a.size();++i)
            if(std::abs(a[i]-b[i])>1e-10) return false;
        return true;
    };
    const auto curve=[](const NativePanel& panel,std::string_view label) -> const PlotCurve& {
        const auto result=std::ranges::find_if(panel.curves,[label](const PlotCurve& item) {
            return item.label==label;
        });
        expect(result!=panel.curves.end(),"Expected trajectory curve: "+std::string(label));
        return *result;
    };
    const auto bounds=[&](const MovieClip::Frame& frame,Point first,Point second) {
        expect(frame && frame->panels.size()==1,"Expected one spatial playback panel.");
        const auto& markers=frame->panels.front().particleMarkers;
        expect(markers.size()==2&&samePoint(markers[0].position,first)&&samePoint(markers[1].position,second),
            "Both particle markers must match their interpolated model coordinates.");
        expect(markers[0].color==Point{.10,.30,.75} && markers[1].color==Point{.75,.30,.10},
            "Playback must retain the source figure's per-body colours.");
    };

    const auto clip=played(initial);
    const auto frameOne=clip->frame(1);
    bounds(frameOne,{0,0,0},{10,1,2});
    expect(frameOne->panels[0].curves.size()==2,"At the first sample only the static reference curves are visible.");
    expect(clip->status().generated && clip->status().retainedBytes<64*1024,
        "A long movie must retain only its samples and a bounded frame cache.");
    clip->advanceTo(202);
    expect(clip->status().playing && clip->status().position==202,"Playback must continue beyond old chapter boundary.");

    check(session.submit(R"p(
        moviepause(film); movieseek(film,3001);
        record halfway=movieinfo(film);
        assert(halfway.position==3001 && halfway.state=="paused" && halfway.display_time==250);
    )p",{},options));
    const auto middle=clip->frame(clip->status().position);
    const double t=2+8.*3000/5999;
    const double tail=t-3;
    const Point end{2+3*(t-4),4,2*(t-4)};
    bounds(middle,end,{8-3*(t-4),2+(t-4),4+3*(t-4)});
    const auto& pane=middle->panels.front();
    const auto& bright=curve(pane,"Particle 1").points;
    const auto& older=curve(pane,"History 1").points;
    expect(bright.size()==3 && samePoint(bright.front(),{tail-2,2*(tail-2),0}) &&
        samePoint(bright[1],{2,4,0}) && samePoint(bright.back(),end),
        "The highlighted trail must use an exact model-time window across irregular samples.");
    expect(older.size()==2 && samePoint(older.back(),bright.front()) &&
        curve(pane,"Newtonian reference 1").points.size()==2,
        "Earlier history and an independently sampled reference must remain distinct paths.");

    check(session.submit("movieseek(film,2);",{},options));
    const auto back=clip->frame(clip->status().position);
    const double dt=8./5999;
    bounds(back,{dt,2*dt,0},{10-dt,1+dt/2,2+dt});
    expect(back->panels[0].curves.size()==4 &&
        samePoint(curve(back->panels[0],"Particle 1").points.front(),{0,0,0}),
        "Seeking backwards must discard later trails and recover the short, current-time path.");

    clip->play(); clip->advanceTo(6001);
    expect(!clip->status().playing && clip->status().position==6000,
        "The timeline must finish on the final sample.");
    bounds(clip->frame(6000),{20,4,12},{-10,8,22});
    check(session.submit(R"p(
        record final_state=movieinfo(film);
        assert(final_state.frames==6000 && final_state.duration_seconds==500);
        assert(abs(final_state.display_time-(500-1/12.0))<1e-10);
    )p",{},options));

    const auto shortened=session.submit(R"p(
        record fast=moviecreate(32,options(times=timestamps,tracks=positions,
            reference_tracks=reference,fps=12,duration_seconds=50,trail_time=3));
        record short_state=movieinfo(fast);
        assert(short_state.frames==600 && short_state.duration_seconds==50);
        movieplay(fast);
    )p",{},options);
    check(shortened);
    const auto faster=played(shortened);
    expect(clip->sameSource(*faster),"Changing duration must reuse the same source figure.");
    const auto frames=faster->frameSource();
    expect(frames.generated() && frames.size()==600,"Export must read generated frames on demand.");
    bounds(frames.at(0),{0,0,0},{10,1,2});
    bounds(frames.at(599),{20,4,12},{-10,8,22});
}

void grid() {
    UiControlSpec slider;
    slider.min = std::int64_t{9'007'199'254'740'993LL};
    slider.max = std::int64_t{9'007'199'254'741'000LL};
    slider.step = std::int64_t{2};
    expect(uiSliderCount(slider) == 4, "The off-grid maximum must be selectable.");
    expect(std::get<std::int64_t>(uiSliderValue(slider, 4)) == 9'007'199'254'741'000LL,
           "Maximum must retain the exact integer.");
    expect(uiSliderPosition(slider, std::int64_t{9'007'199'254'740'994LL}) == 1,
           "An exact tie must choose the higher position.");
    slider.min = 0.0;
    slider.max = 1.0;
    slider.step = 0.3;
    expect(uiSliderCount(slider) == 4 && uiSliderValue(slider, 4) == UiValue(1.0),
           "A real off-grid maximum must be selectable.");
}

void lifecycle() {
    InterpreterSession session;
    const auto initial = session.runFile(setup);
    check(initial);
    const auto id = solePanel(initial).id;
    expect(!solePanel(initial).inlinePlacement && initial.output.empty(), "Setup must be inert.");
    const auto changed = session.interactiveInput({id, {{"gain", 0.75}, {"overlay", true}}, {}, UiInputKind::Change});
    check(changed);
    expect(changed.output.size() == 1 && changed.output[0].find("3 0.75 0") != std::string::npos,
           "Changes sharing the default callback must run it once with committed values.");
    const auto duplicate = session.interactiveInput({id, {{"gain", 0.75}}, {}, UiInputKind::Change});
    check(duplicate);
    expect(duplicate.output.empty(), "Duplicate changes must be silent.");
    const auto selected = session.interactiveInput({id, {{"word", std::string("right")}}, {}, UiInputKind::Change});
    check(selected);
    expect(selected.output.size() == 1 && selected.output[0].find("chosen") != std::string::npos,
           "The explicit control handler must replace the default handler.");
    const auto staged = session.interactiveInput({id, {{"n", std::int64_t{5}}}, {}, UiInputKind::Change});
    expect(!staged.ok(), "A staged binding cannot be committed by a live input.");
    const auto run = session.interactiveInput({id, {{"n", std::int64_t{5}}}, "apply", UiInputKind::Run});
    check(run);
    expect(run.output.size() == 1 && run.output[0].find("5 0.75 0") != std::string::npos,
           "Run must commit the staged binding before the callback.");
    const auto clicked = session.interactiveInput({id, {}, "clicks", UiInputKind::Button});
    check(clicked);
    expect(control(solePanel(clicked), "clicks").value == UiValue(std::int64_t{1}),
           "The button count must increment once.");
    const auto failed = session.interactiveInput({id, {{"n", std::int64_t{7}}}, {}, UiInputKind::Run});
    expect(!failed.ok() && failed.figureActions.empty() &&
           control(solePanel(failed), "n").value == UiValue(std::int64_t{7}),
           "Failed callbacks must preserve committed settings while discarding their figures.");
    const auto written = session.submit("gain=0.25;");
    check(written);
    expect(written.output.empty() && control(solePanel(written), "gain").value == UiValue(0.25),
           "Programmatic writes must update controls silently.");
    UiInput action{id, {{"n", std::int64_t{5}}}, {}, UiInputKind::Run, {{"gain", 0.75}}};
    const auto captured = session.interactiveInput(action);
    check(captured);
    expect(captured.output[0].find("5 0.75 1") != std::string::npos &&
           control(solePanel(captured), "gain").value == UiValue(0.25),
           "Accepted action settings must survive a conflicting programmatic write.");
    const auto cleared = session.submit("clear gain; real gain=0.5;");
    check(cleared);
    expect(!control(solePanel(cleared), "gain").error.empty(), "A replacement binding cannot resurrect a cleared slot.");
    const auto closed = session.interactiveInput({id, {}, {}, UiInputKind::Close});
    check(closed);
    expect(closed.uiPanels && closed.uiPanels->empty(), "Closing a panel must publish its removal.");
    expect(!session.interactiveInput({id, {}, {}, UiInputKind::Run}).ok(), "A retired panel ID must be rejected.");
}

void savedSetup() {
    InterpreterSession session;
    ExecutionOptions options;
    options.backgroundOrigin.document = "doc";
    options.backgroundOrigin.cell = "setup";
    const auto first = session.runCell(setup, {}, options);
    check(first);
    expect(solePanel(first).inlinePlacement, "A worksheet must default to inline controls.");
    auto saved = solePanel(first);
    for (auto& item : saved.controls)
        if (item.key == "gain") item.value = 0.5;
        else if (item.key == "n") item.staged = std::int64_t{9};
    options.uiRestoredPanels = {saved};
    const auto second = session.runCell(setup, {}, options);
    check(second);
    const auto& current = solePanel(second);
    expect(current.id != saved.id && second.output.empty(), "Rerunning setup must replace the live panel and stay inert.");
    expect(control(current, "gain").value == UiValue(0.5) &&
           control(current, "n").staged == UiValue(std::int64_t{9}),
           "Saved committed and staged values must restore separately.");
    const auto applied = session.interactiveInput({current.id, {}, {}, UiInputKind::Run});
    check(applied);
    expect(control(solePanel(applied), "n").value == UiValue(std::int64_t{9}) &&
           !control(solePanel(applied), "n").staged, "An explicit Run must apply restored draft values.");
}

void themeValidation() {
    const auto defaults = execute(R"(
        figure(1);
        record panel=uipanel("defaults",1,options());
        uishow(panel);
    )");
    check(defaults);
    expect(solePanel(defaults).appearance == UiPanelAppearance{}, "Older panels must use the Studio theme.");

    const auto themed = execute(R"(
        figure(1);
        record panel=uipanel("custom",1,options(theme="paper", accent="#3d6A78", title="Solver settings"));
        uishow(panel);
    )");
    check(themed);
    const auto& style = solePanel(themed).appearance;
    expect(style.theme == UiPanelTheme::Paper && style.accent == "#3d6A78" &&
           style.title == "Solver settings", "An articulated panel theme must reach the presentation snapshot.");

    const auto diagnose = [](std::string_view options, std::string_view diagnostic) {
        const auto source = std::string("figure(1); record panel=uipanel(\"custom\",1,options(") +
            std::string(options) + ")); uishow(panel);";
        const auto result = execute(source);
        expect(result.status == ExecutionStatus::RuntimeError && !result.runtimeDiagnostics.empty() &&
               result.runtimeDiagnostics.front().message.find(diagnostic) != std::string::npos,
               "An invalid appearance option must fail with a relevant diagnostic.");
    };
    diagnose(R"(theme="unknown")", "studio, paper or graphite");
    diagnose(R"(accent="#35gg77")", "#RRGGBB");
    diagnose("title=\"" + std::string(257,'a') + "\"", "256 UTF-8 bytes");
}

void rejectedBindings() {
    const auto expression = execute(R"(
        figure(41); real gain=1;
        record panel=uipanel("demo",41,options());
        uislider(panel,"gain",gain+1,options(min=0,max=2,step=1));
    )");
    expect(expression.status == ExecutionStatus::StaticError, "A binding expression must fail checking.");
    const auto forged = execute(R"(
        record forged=options(key="fake");
        uishow(forged);
    )");
    expect(forged.status == ExecutionStatus::RuntimeError, "An ordinary options record cannot forge a handle.");
    const auto inlineScript = execute(R"(
        figure(41); record p=uipanel("demo",41,options(placement="inline"));
    )");
    expect(inlineScript.status == ExecutionStatus::RuntimeError, "A script cannot request inline placement.");
}
} // namespace

int main() {
    try {
        capabilities();
        grid();
        if (penta::interactiveToolboxAvailable()) {
            trajectoryMovies();
            lifecycle();
            savedSetup();
            rejectedBindings();
            themeValidation();
        }
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
