#include "runtime/interpreter.hpp"
#include "language/lexer.hpp"
#include "language/multiphysics_names.hpp"

#include <algorithm>
#include <cmath>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace penta;
int checks = 0;

void expect(bool ok, const std::string& message) {
    if (!ok) throw std::runtime_error(message);
    ++checks;
}

void verify(const runtime::ExecutionResult& result, std::string_view source, std::string_view code={}) {
    std::string diagnostics;
    bool matched = false;
    const auto inspect = [&](const auto& messages) {
        for (const auto& d : messages) {
            diagnostics += d.code + " " + d.message + "\n";
            if (d.code == code) matched = true;
        }
    };
    inspect(result.analysis.diagnostics);
    inspect(result.runtimeDiagnostics);
    const auto expected = code.empty() ? runtime::ExecutionStatus::Success :
        code.front() == 'E' ? runtime::ExecutionStatus::StaticError : runtime::ExecutionStatus::RuntimeError;
    expect(result.status == expected && (code.empty() || matched),
           std::string(source) + "\nExpected " + (code.empty() ? "success" : std::string(code)) + "\n" + diagnostics);
}

void verifyPlot(const runtime::ExecutionResult& result, double low, double high) {
    int plots = 0;
    for (const auto& action : result.figureActions) {
        if (action.kind != runtime::FigureActionKind::Plot || !action.mesh) continue;
        const auto& mesh = *action.mesh;
        expect(!mesh.triangles.empty() && !mesh.points.empty() && mesh.scalars.size() == mesh.points.size(),
               "Expected a triangulated solution with one scalar per point.");
        const auto [lo,hi] = std::minmax_element(mesh.scalars.begin(),mesh.scalars.end());
        expect(std::abs(*lo-low) < 1e-5 && std::abs(*hi-high) < 1e-5,
               "Plot scalar range does not match the selected solution coordinate.");
        ++plots;
    }
    expect(plots == 1,"Expected a single solution plot.");
}

void frontend() {
    for (const auto& cmd : language::multiphysicsCommands) {
        const auto tokens = language::lex(cmd.name);
        expect(tokens.tokens.front().kind == language::TokenKind::Builtin,std::string(cmd.name));
    }
    for (const char* source : {
        R"(record bad=mpevent(mpmodel("m"),1,options(time=0));)",
        R"(record bad=mpsweep(mpmodel("m"),"x",1,mpmodel("m"));)",
        R"(mpsave(mpmodel("m"),"invalid.mpstate");)",
        R"(record bad=mpload(42);)",
        R"(record bad=mpfsi("water",mpmodel("wall"));)","record bad=mpmotion(1);",
        R"(record bad=mpfsibenchmark(2);)",R"(record bad=mpdynamics(mpmodel("m"),1);)",
        R"(record bad=mpresume(mpmodel("m"));)",
        R"(record bad=mpions(mpmodel("m"),"nernst");)",
        R"(record bad=mpmembrane(4,"passive");)",
        R"(record bad=mpcell(options(cells=1),3);)",
        R"(record bad=mpmodel(3);)",
        R"(record bad=mpweaksolve(1);)", R"(record bad=mpunknown(mpmodel("m"),2);)",
        R"(record bad=mpessential(mpmodel("m"),"a",23,0);)",
        R"(record bad=mpweakproduct(mpmodel("m"),"a","a","a","complex");)",
        R"(record bad=mpverify(mpmodel("m"),"0");)", R"(real bad=mporder(1,1);)",
        R"(record bad=mpenergy(mpmodel("m"),"u",3);)",
        R"(record bad=mpcoupling(mpmodel("m"),"thermal_expansion","T",2);)",
        R"(matrix bad=mpforce(mpmodel("m"),"support");)",
        R"(mpslice(mpmodel("m"));)",
        R"(record bad=mpphysics(mpmodel("m"),3,"X");)",
        R"(record bad=mpphysics(mpmodel("m"),"heat_transfer","X",1);)",
        R"(record bad=mpreaction(mpmodel("m"),"A,B",1,"A","1/s");)",
        R"(record bad=mpreaction(mpmodel("m"),"A,B",[-1,1],42,"1/s");)",
        R"(record bad=mpexchange(mpmodel("m"),"u","s",42,"W/m^2");)",
        R"(record bad=mpexchange(mpmodel("m"),"u","s","u-s");)",
        R"(record bad=mpresult(mpmodel("m"),"V");)",
        R"(record bad=mpequation(mpmodel("m"),"u",2);)",
        R"(record bad=mpcouple(mpmodel("m"),"joule_heating",2,"T");)",
        R"(record bad=mpselect(mpmodel("m"),"wall");)",
        R"(record bad=mpparameter(mpmodel("m"),"h","1","W");)",
        R"(record bad=mptransfer(mpmodel("m"),"join","a","b",1,"W");)",
        R"(record bad=mpkinetics(mpmodel("m"),"g",0);)",
        R"(real bad=mpintegrate(mpmodel("m"));)",
        R"(real bad=mpaverage(mpmodel("m"));)",
        R"(real bad=mpbalance(mpmodel("m"));)",
        R"(real bad=mpflux(mpmodel("m"),"face");)",
        R"(matrix bad=mptrace(mpmodel("m"),"face");)",
        R"(matrix bad=mpjump(mpmodel("m"),"a","b");)",
        R"(matrix bad=mpprobe(mpsolve(mpstudy(mpmodel("m"),"u")),1);)",
        R"(record bad=mpconvergence(mpmodel("m"));)",
        R"(record bad=mpconvergence(mpstudy(mpmodel("m"),"u"),1);)",
        R"(record bad=mpsolve(mpmodel("m"));)",
        R"(mpplot(mpmodel("m"));)",
        R"(real bad=mpconvert([1,2],"m","mm");)",
        R"(record bad=mpcomponent(mpmodel("m"),"part",mpmodel("other"));)"
    }) verify(runtime::execute(source),source,"E2297");
}

void cellularStudies() {
    runtime::InterpreterSession session;
    auto run=[&](std::string_view program,std::string_view error={}) {
        verify(session.submit(program,{},{}),program,error);
    };
    run(R"p(
record display_mesh=cadmesh(cadrectangle(0,0,1,1),0.25);
record anion=mpions(display_mesh,"nernst",options(valence=-1));
assert(anion.metrics.equilibrium<0 && size(anion.solutions.negative.values,1)==display_mesh.node_count);
record redox=mpions(display_mesh,"electrode");
assert(redox.metrics.current>0 && redox.metrics.current<redox.metrics.limiting_current);
record patch=mpmembrane(display_mesh,"passive",options(cm_gradient=1));
assert(abs(patch.metrics.final_voltage+58.67879441)<1e-6);
)p");
    run(R"p(
record current=mpresult(patch,"ionic_current");
assert(current.unit=="uA/cm^2" && size(current.samples,2)==numel(patch.times));
mpplot(current,options(frame=1));
mpplot(anion,options(field="potential"));
)p");
    run(R"p(
record volume=cadmesh(cadbox(0,0,0,60,15,15),5);
record charged=mpcell(volume,"resolved");
assert(charged.metrics.mass_error<1e-9 && charged.metrics.minimum_concentration>0);
assert(charged.metrics.poisson_error<1e-8 && charged.metrics.equilibrium_error<0.95);
assert(size(charged.solutions.charge.samples,2)==11);
mpslice(charged,options(field="charge",plane="xy",position=7.5,planar=true,frame=3));
mpslice(mpresult(charged,"charge"),options(plane="yz",position=30));
matrix energy=charged.traces.free_energy;
assert(energy(end)<energy(1));
record diffused=mpcell(volume,"calcium");
assert(diffused.metrics.final_range<diffused.metrics.initial_range);
)p");
    for(const char* program:{
        R"(record bad=mpmembrane(display_mesh,"nernst");)",
        R"(record bad=mpions(display_mesh,"nernst",options(misspelt=0));)",
        R"(record bad=mpions(display_mesh,"diffusion",options(permeability_plus=1));)",
        R"(record bad=mpmembrane(display_mesh,"passive",options(cm=0));)",
        R"(record bad=mpcell(display_mesh,"calcium");)",
        R"(record bad=mpcell(volume,"coupled");)",
        R"(record bad=mpcell(volume,"swelling",options(steps=3,frames=5));)",
        R"(record bad=mpcell(volume,"resolved",options(bulk=-1));)",
        R"(mpslice(charged,options(plane="xz",position=40));)",
        R"(mpslice(charged,options(plane="xy",position=5,frame=12));)",
        R"(mpslice(charged,options(plane="xx",position=5));)",
        R"(mpplot(charged,options(deformation_scale=1));)",
        R"(mpplot(patch,options(frame=100000));)"
    }) run(program,"R2297");
}

void weakStudies() {
    runtime::InterpreterSession session;
    runtime::ExecutionOptions options;
    options.maxOperations=10000000;
    options.dataDirectory=std::filesystem::temp_directory_path()/
        ("penta-weak-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    expect(std::filesystem::create_directory(options.dataDirectory),"Weak checkpoint directory unavailable.");
    auto run=[&](std::string_view script,std::string_view error={}) {
        auto result=session.submit(script,{},options);
        verify(result,script,error);
    };
    run(R"p(
record grid=cadmesh(cadrectangle(0,0,1,1),0.35);
record m=mpcomponent(mpmodel("Relaxation"),"plate",grid);
m=mpunknown(m,"u",options(initial="1+x"));
m=mpweak(m,"u",options(value="u_t+u"));
record sol=mpweaksolve(m,options(times=[0,0.1,0.2]));
mpsave(sol,"weak.mpstate");
record resumed=mpresume(mpload("weak.mpstate"),options(times=[0.2,0.3,0.4]));
record uninterrupted=mpweaksolve(m,options(times=[0,0.1,0.2,0.3,0.4]));
assert(norm(resumed.values-uninterrupted.values)<1e-9);
assert(abs(resumed.integral-1.5/(1.1^4))<1e-9);
record spatial=mpverify(resumed,"(1+x)/1.4641");
assert(spatial.l2_error<1e-9);
mpplot(resumed);
)p");
    // The second submission sees the concrete record rather than a call schema.
    run(R"p(record audit=mpverify(sol,"(1+x)/1.21"); assert(audit.l2_error<1e-9);)p");
    for(auto script:{
        R"(record bad=mpweaksolve(m,options(times=[0,0]));)",
        R"(record bad=mpweaksolve(m,options(typo=true));)",
        R"(record bad=mpweaksolve(m,options(method="invalid"));)",
        R"(record bad=mpresume(sol,options(times=[0,0.1]));)",
        R"(record bad=mpweaksolve(mplink(m,"u","missing"));)",
        R"(record bad=mpweaksolve(mplaw(m,"cond",options(values=1,unit="m",expected_unit="s")));)",
        R"(record bad=mpweaksolve(mpweak(m,"u",options(value="absent")));)",
        R"(real bad=mporder([1,1],[1,2]);)"
    }) run(script,"R2297");
#ifdef PENTA_MP_TEST_PETSC
    run(R"p(
record pc=mpcomponent(mpmodel("PETSc check"),"plate",cadmesh(cadrectangle(0,0,1,1),0.12));
pc=mpunknown(pc,"temperature",options(initial=0));
pc=mpweak(pc,"temperature",options(dx="temperature_x",dy="temperature_y",
    value="temperature+temperature^3-(2*pi^2+1)*cos(pi*x)*cos(pi*y)-(cos(pi*x)*cos(pi*y))^3"));
record direct=mpweaksolve(pc);
record krylov=mpweaksolve(pc,options(method="petsc",preconditioner="ilu"));
assert(krylov.linear_iterations>0 && norm(krylov.values-direct.values)<1e-7);
)p");
#endif
    std::filesystem::remove(options.dataDirectory/"weak.mpstate");
    std::filesystem::remove(options.dataDirectory);
}

void movingStudies() {
    runtime::InterpreterSession session;
    runtime::ExecutionOptions options;
    options.maxOperations=10000000;
    options.dataDirectory=std::filesystem::temp_directory_path()/
        ("penta-motion-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    expect(std::filesystem::create_directory(options.dataDirectory),"Motion checkpoint directory unavailable.");
    auto run=[&](std::string_view script,std::string_view error={}) {
        auto result=session.submit(script,{},options);
        verify(result,script,error);
        return result;
    };
    run(R"p(
record sample_grid=cadmesh(cadrectangle(0,0,1,1),0.33);
record box_model=mpcomponent(mpmodel("Moving box"),"box",sample_grid);
record wall=mpmotion(box_model,options(x="0.05*t*x",times=[0,0.25,0.5]));
assert(abs(wall.measure-1.025)<1e-9 && wall.gcl_error<1e-9);
mpplot(wall,options(frame=1,quantity="quality",show_mesh=true));
record bath=mpmovingtransport(box_model,options(times=[0,0.2,0.4],y="0.1*t*y",remesh_quality=0.99,
    initial="1+x",surface_initial=0,diffusion=0.1,adsorption=0.3,desorption=0.02));
mpsave(bath,"moving.mpstate");
record continued=mpresume(mpload("moving.mpstate"),options(end_time=0.6));
record complete_run=mpmovingtransport(box_model,options(times=[0,0.2,0.4,0.6],y="0.1*t*y",remesh_quality=0.99,
    initial="1+x",surface_initial=0,diffusion=0.1,adsorption=0.3,desorption=0.02));
assert(continued.remeshes==1 && continued.times(1)==0.4);
assert(norm(continued.values-complete_run.values)<1e-9 && mpbalance(continued)<1e-9);
assert(norm(continued.surface_values-complete_run.surface_values)<1e-9);
record film=mpmovingtransport(box_model,options(times=[0,1],surface_initial=1,x="t*x",y="t*y"));
assert(abs(film.surface_inventory(2)-4)<1e-9 && abs(film.surface_values(1)-0.5)<1e-9);
mpplot(film,options(quantity="surface"));
record pool=mpselect(box_model,"water","region");
pool=mpselect(pool,"shell","boundary");
pool=mpmaterial(pool,"fluid","water",options(density=1,dynamic_viscosity=0.2));
pool=mpphysics(pool,"laminar_flow","v");
pool=mpboundary(pool,"v","shell","moving_wall");
record short_run=mpale(pool,options(times=[0,0.1,0.2],x="t*t",scheme="bdf2"));
mpsave(short_run,"fluid.mpstate");
record long_run=mpale(pool,options(times=[0,0.1,0.2,0.35],x="t*t",scheme="bdf2"));
record tail_run=mpresume(mpload("fluid.mpstate"),options(end_time=0.35));
assert(norm(tail_run.velocity-long_run.velocity,"fro")<1e-9);
assert(norm(tail_run.pressure-long_run.pressure)<1e-8);
record curved_paths=mppathline(tail_run,[0.45,0.3]);
assert(numel(curved_paths.times)>=2);
record beam_run=mpfsibenchmark("FSI2",options(times=[0,0.002]));
mpsave(beam_run,"beam.mpstate");
record beam_tail=mpresume(mpload("beam.mpstate"),options(end_time=0.004));
record beam_all=mpfsibenchmark("FSI2",options(times=[0,0.002,0.004]));
assert(norm(beam_all.tip-beam_tail.tip)<1e-12);
assert(norm(beam_all.velocity-beam_tail.velocity,"fro")<1e-10);
mpplot(beam_tail,options(quantity="work"));
)p");
    run(R"p(
% Stretch the square by 1% and hold both ends. Zero Poisson ratio makes
% u_x=0.01*x and u_y=0 an exact solution at every time.
record grid=cadmesh(cadrectangle(0,0,1,1),0.22);
record m=mpcomponent(mpmodel("Held extension"),"strip",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"polymer","body",options(young_modulus=1000,poisson_ratio=0,density=1));
m=mpphysics(m,"solid_mechanics","u",options(mode="plane_stress"));
m=mpboundary(m,"u","left","fixed");
m=mpboundary(m,"u","right","displacement",options(value=[0.01,0],unit="m"));
record part=mpdynamics(m,options(order=1,times=[0,0.125,0.25],initial_x="0.01*x",
    spectral_radius=0.6,relaxation_fraction=0.6,relaxation_time=0.25));
mpsave(part,"relaxation.mpstate");
record resumed=mpresume(mpload("relaxation.mpstate"),options(times=[0.25,0.5]));
record whole_run=mpdynamics(m,options(order=1,times=[0,0.125,0.25,0.5],initial_x="0.01*x",
    spectral_radius=0.6,relaxation_fraction=0.6,relaxation_time=0.25));
assert(abs(resumed.times(1)-0.25)<1e-14 && abs(resumed.times(end)-0.5)<1e-14);
assert(abs(resumed.strain_energy-0.05*(0.4+0.6*exp(-4)))<1e-9);
assert(abs(resumed.stress(1,1)-10*(0.4+0.6*exp(-2)))<1e-8);
assert(norm(resumed.displacement-whole_run.displacement,"fro")<1e-10);
assert(norm(resumed.relaxed-whole_run.relaxed,"fro")<1e-10);
assert(abs(resumed.strain_energy-whole_run.strain_energy)<1e-10);
)p");
    run(R"p(
% A spatially uniform load on a free body excites pure translation.
% At omega=2 rad/s the amplitude is 5/(-4+i), including mass damping.
record amplitude_grid=cadmesh(cadrectangle(0,0,1,1),0.35);
record amplitude_model=mpcomponent(mpmodel("Uniform forcing"),"slab",amplitude_grid);
amplitude_model=mpselect(amplitude_model,"body","region");
amplitude_model=mpmaterial(amplitude_model,"elastic","body",options(young_modulus=1000,poisson_ratio=0.25,density=2));
amplitude_model=mpphysics(amplitude_model,"solid_mechanics","u",options(mode="plane_stress",body_force=[10,0]));
real hz=1/acos(-1);
record drive=mpdynamics(amplitude_model,options(type="harmonic",order=1,mass_damping=0.5,frequencies=[0.5*hz,hz]));
assert(abs(drive.displacement(1,1)+20/17)<1e-8);
assert(abs(drive.imaginary(1,1)+5/17)<1e-8);
assert(abs(drive.amplitude(2)-5/sqrt(17))<1e-8 && drive.residual<1e-8);
)p");
    for(auto text:{
        R"(record bad=mpmotion(box_model,options(times=[0,1],x="-2*x*t"));)",
        R"(record bad=mpmotion(box_model,options(times=[0,0],x=0));)",
        R"(record bad=mpmotion(box_model,options(times=[0,1],x=0,nonsense=1));)",
        R"(record bad=mpmovingtransport(box_model,options(times=[0,1],x=0,algebra="H",initial=[1,2]));)",
        R"(record bad=mpfsibenchmark("FSI3");)",
        R"(record bad=mpresume(short_run,options(times=[0,0.3]));)",
        R"(record bad=mpframe(beam_run,3);)",
        R"(record bad=mpdynamics(m,options(type="unknown"));)",
        R"(mpplot(wall,options(quantity="pressure"));)",
        R"(record bad=mpale(pool,options(times=[0,1],x=0,scheme="unknown"));)"
    }) run(text,"R2297");
    for(auto file:{"moving.mpstate","fluid.mpstate","beam.mpstate","relaxation.mpstate"})
        std::filesystem::remove(options.dataDirectory/file);
    std::filesystem::remove(options.dataDirectory);
}

void fluidDynamics() {
    runtime::InterpreterSession session;
    runtime::ExecutionOptions options;
    options.maxOperations=10000000;
    options.dataDirectory=std::filesystem::temp_directory_path()/
        ("penta-flow-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    expect(std::filesystem::create_directory(options.dataDirectory),"Flow checkpoint directory unavailable.");
    auto run=[&](std::string_view script,std::string_view error={}) {
        auto result=session.submit(script,{},options);
        verify(result,script,error);
        return result;
    };
    run(R"p(
record mesh=cadmesh(cadrectangle(0,0,2,1),0.31);
record m=mpcomponent(mpmodel("Duct"),"channel",mesh);
m=mpselect(m,"all","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[2,0,0,2,1,0]));
m=mpselect(m,"wall","boundary",options(box=[0,0,0,2,0,0]));
m=mpmaterial(m,"water","all",options(density=1,dynamic_viscosity="1+0*t"));
m=mpphysics(m,"creeping_flow","flow");
m=mpboundary(m,"flow","left","normal_pressure",options(value=16));
m=mpboundary(m,"flow","right","normal_pressure",options(value=0));
record v=mpsolve(mpstudy(m,"flow"));
assert(abs(v.max_speed-1)<0.01 && v.divergence_l2<1.e-8);
matrix center=mpprobe(v,[1,0.5]);
assert(abs(center(1)-1)<1e-9);
assert(norm(mpprobe(v,[1,0.5],options(quantity="pressure"))-[8])<1e-8);
assert(abs(mpflowrate(v,"right")-2/3)<1e-8);
assert(abs(mpbalance(v))<1e-9);
matrix wall=mpforce(v,"wall");
assert(abs(wall(1)-8)<1e-7);
)p");
    run(R"p(record lines=mpstreamline(v,[0.2,0.5],options(max_steps=4,step=0.1));
assert(abs(lines.points(end,1)-0.6)<1e-8);
assert(lines.offsets(2)==6);
mpplot(v,options(quantity="pressure",seeds=[0.1,0.25;0.1,0.75]));)p");
    run(R"p(
record a=mpphysics(m,"algebra_transport","q",options(diffusivity=0.01,algebra="H",width=4,initial=[1,2,3,4]));
a=mpboundary(a,"q","left","inlet",options(value=[1,2,3,4]));
a=mpboundary(a,"q","right","outlet");
a=mpcoupling(a,"fluid_transport","flow","q");
record coupled=mpsolve(mpstudy(a,"flow,q"));
record q=mpresult(coupled,"q");
matrix sample=mpprobe(q,[1,0.5]);
assert(norm(sample-[1,2,3,4])<1e-7);
assert(norm(q.balances)<1e-8);
mpplot(q,options(coordinate=2));
)p");
    // Save the four transported coordinates along with adaptive velocity
    // snapshots. Uniform data should survive time stepping and resumption.
    run(R"p(
record combined_run=mpsolve(mpstudy(a,"flow,q",options(type="transient",times=[0,0.04,0.08],step=0.01,adaptive=true,absolute_tolerance=1e-4,relative_tolerance=0.005)));
record mid=mpresult(mpframe(combined_run,2),"q");
assert(norm(mpprobe(mid,[1,0.5])-[1,2,3,4])<1e-7);
mpsave(combined_run,"coupled.mpstate");
record resumed=mpresume(mpload("coupled.mpstate"),options(end_time=0.1));
record last=mpresult(resumed,"q");
assert(norm(mpprobe(last,[1,0.5])-[1,2,3,4])<1e-7);
assert(combined_run.steps>8 && combined_run.rejected_steps>0 && norm(last.balances)<1e-8);
)p");
    std::filesystem::remove(options.dataDirectory/"coupled.mpstate");
    run(R"p(
record b=mpsolve(mpstudy(m,"flow",options(type="transient",times=[0,0.05,0.1],step=0.025,events=[0.04])));
assert(b.steps==5);
record paths=mppathline(b,[0.2,0.5],options(step=0.01));
assert(paths.points(end,1)>0.2);
record middle=mpframe(b,2);
assert(abs(middle.time-0.05)<1e-10);
mpsave(b,"flow.mpstate");
record readback=mpload("flow.mpstate");
record next=mpresume(readback,options(end_time=0.15));
record first=mpframe(next,1);
assert(abs(next.time-0.15)<1e-10);
assert(norm(first.values-b.values,"fro")<1e-8);
)p");
    // The driving potential has a constant negative x-gradient. At
    // charge density 8 this adds another 8 N/m^3 to the pressure drive.
    run(R"p(
record conductor=mpcomponent(mpmodel("Electric"),"channel",mesh);
conductor=mpselect(conductor,"all","region");
conductor=mpselect(conductor,"left","boundary",options(box=[0,0,0,0,1,0]));
conductor=mpselect(conductor,"right","boundary",options(box=[2,0,0,2,1,0]));
conductor=mpmaterial(conductor,"bulk","all");
conductor=mpphysics(conductor,"electrostatics","phi",options(permittivity=1,charge_density=0));
conductor=mpboundary(conductor,"phi","left","fixed",options(value=2,unit="V"));
conductor=mpboundary(conductor,"phi","right","fixed",options(value=0,unit="V"));
record electric=mpsolve(mpstudy(conductor,"phi"));
record driven=mpcoupling(m,"electric_force","phi","flow",options(solution=electric,charge_density=8));
record fast=mpsolve(mpstudy(driven,"flow"));
assert(abs(mpflowrate(fast,"right")-4/3)<1e-7);
)p");
    // The first implicit step ends on the event with the old pressure.
    // An uninterrupted run and a clean restart at the event agree.
    run(R"p(
record pulse=mpcomponent(mpmodel("Switch"),"channel",mesh);
pulse=mpselect(pulse,"all","region");
pulse=mpselect(pulse,"left","boundary",options(box=[0,0,0,0,1,0]));
pulse=mpselect(pulse,"right","boundary",options(box=[2,0,0,2,1,0]));
pulse=mpmaterial(pulse,"water","all",options(density=1,dynamic_viscosity=1));
pulse=mpphysics(pulse,"creeping_flow","flow");
pulse=mpboundary(pulse,"flow","left","normal_pressure",options(value=16,switch_times=[0.04],factors=[0,1]));
pulse=mpboundary(pulse,"flow","right","normal_pressure",options(value=0));
record ramp=mpsolve(mpstudy(pulse,"flow",options(type="transient",times=[0,0.1],step=0.06)));
assert(ramp.steps==2 && abs(ramp.event_times(1)-0.04)<1e-12);
record before=mpsolve(mpstudy(pulse,"flow",options(type="transient",times=[0,0.04],step=0.06)));
assert(before.max_speed<1e-10);
record after=mpresume(before,options(end_time=0.1));
assert(after.max_speed>0.1 && norm(after.values-ramp.values,"fro")<1e-9);
)p");
    for (auto text:{
        R"(record bad=mpsolve(mpstudy(pulse,"flow"));)",
        R"(mpplot(v,options(planar=true));)",
        R"(record bad=mpframe(b,0);)",R"(record bad=mpframe(b,4);)",
        R"(record bad=mpstudy(m,"flow",options(order=1));)",
        R"(record bad=mpstudy(m,"flow",options(step=1));)",
        R"(record bad=mpsolve(mpstudy(m,"flow",options(type="transient",times=[0,0])));)",
        R"(record bad=mpstreamline(v,[4,1]);)",
        R"(record bad=mppathline(v,[0,0]);)",
        R"(mpplot(v,options(quantity="temperature"));)",
        R"(record bad=mpresume(b,options(times=[0.01,0.2]));)",
        R"(real bad=mpflowrate(v,"all");)"
    }) run(text,"R2297");
    std::filesystem::remove(options.dataDirectory/"flow.mpstate");
    std::filesystem::remove(options.dataDirectory);
}

void solidMechanics() {
    runtime::InterpreterSession session;
    runtime::ExecutionOptions options;
    options.maxOperations=10000000;
    auto run=[&](std::string_view script,std::string_view error={}) {
        auto result=session.submit(script,{},options);
        verify(result,script,error);
        return result;
    };
    auto patch=run(R"p(
record geometry=cadmesh(cadrectangle(0,0,2,1),0.28);
record patch=mpcomponent(mpmodel("Patch"),"sample",geometry,options(thickness=2,thickness_unit="mm"));
patch=mpselect(patch,"body","region");
patch=mpselect(patch,"base","boundary",options(box=[0,0,0,2,0,0]));
patch=mpselect(patch,"left","boundary",options(box=[0,0,0,0,1,0]));
patch=mpselect(patch,"right","boundary",options(box=[2,0,0,2,1,0]));
patch=mpmaterial(patch,"bar","body",options(young_modulus=2e9,poisson_ratio=0.25));
record solid=mpphysics(patch,"solid_mechanics","u",options(mode="plane_stress"));
record guide=mpboundary(solid,"u","left","roller");
guide=mpboundary(guide,"u","base","roller",options(axis="y"));
record pulled=mpboundary(guide,"u","right","traction",options(value=[2,0],unit="MPa"));
record sol=mpsolve(mpstudy(pulled,"u",options(order=2,solver="direct")));
matrix u=mpprobe(sol,[2,0;1,1]);
matrix f=mpforce(sol,"left");
assert(abs(u(1,1)-0.002)<1e-10 && abs(u(2,2)+0.00025)<1e-10);
assert(abs(f(1)+4000)<1e-5 && abs(sol.strain_energy-4)<1e-7);
assert(size(sol.stress,2)==6 && size(sol.principal_directions,2)==9);
assert(abs(sol.principal_stress(1,1)-2e6)<1e-4);
assert(abs(sol.hydrostatic_pressure(1)+2e6/3)<1e-4);
mpplot(sol,options(quantity="stress_xx",deformation_scale=25,show_original=true,vectors="principal_stress_1"));
)p");
    verifyPlot(patch,2e6,2e6);
    expect(!patch.figureActions.back().mesh->segments.empty(),"Expected original geometry and direction arrows.");
    run(R"p(
record hot=mpphysics(patch,"heat_transfer","T",options(conductivity=1,initial=300));
hot=mpboundary(hot,"T","left","fixed",options(value=325,unit="K"));
record heat=mpsolve(mpstudy(hot,"T",options(order=1)));
record free_model=mpcoupling(guide,"thermal_expansion","T","u",options(alpha=1e-5,reference_temperature=300,solution=heat));
record expanded=mpsolve(mpstudy(free_model,"u",options(order=2)));
matrix tip=mpprobe(expanded,[2,1]);
assert(abs(tip(1)-0.0005)<1e-10 && abs(tip(2)-0.00025)<1e-10);
record mixed=mpphysics(patch,"solid_mechanics","v",options(formulation="mixed"));
mixed=mpboundary(mixed,"v","left","fixed");
mixed=mpboundary(mixed,"v","right","pressure",options(value=1,unit="kPa"));
record soft=mpsolve(mpstudy(mixed,"v",options(solver="minres")));
assert(numel(soft.pressure)==soft.pressure_dofs && abs(soft.reaction_force(1)-2)<1e-6);
mpplot(soft,options(quantity="pressure",vectors="displacement"));
)p");
    for(auto script:{
        R"(record bad=mpsolve(mpstudy(solid,"u"));)",
        R"(record bad=mpsolve(mpstudy(pulled,"u",options(type="transient")));)",
        R"(record bad=mpsolve(mpstudy(pulled,"u",options(max_dofs=2)));)",
        R"(record bad=mpsolve(mpstudy(pulled,"u",options(solver="bogus")));)",
        R"(record bad=mpsolve(mpstudy(mixed,"v",options(order=1)));)",
        R"(record bad=mpsolve(mpstudy(mpboundary(guide,"u","right","pressure",options(value=1,unit="m")),"u"));)",
        R"(record bad=mpsolve(mpstudy(mpboundary(guide,"u","right","roller",options(axis="z")),"u"));)",
        R"(record bad=mpsolve(mpstudy(mpcoupling(guide,"thermal_expansion","T","u",options(alpha=1e-5,reference_temperature=300)),"u"));)",
        R"(record bad=mpsolve(mpstudy(mpcoupling(guide,"chemical_swelling","T","u",options(beta=1,reference_concentration=0,solution=heat)),"u"));)",
        R"(record bad=mpsolve(mpstudy(mpenergy(guide,"u","bad_symbol+1"),"u"));)",
        R"(mpplot(sol,options(quantity="stress_zzzz"));)",
        R"(mpplot(sol,options(quantity="pressure"));)",
        R"(mpslice(sol,options(plane="xy",position=0));)",
        R"(matrix bad=mpforce(heat,"left");)",
        R"(matrix bad=mpforce(sol,"body");)",
        R"(matrix bad=mpprobe(sol,[4,1]);)"
    }) run(script,"R2297");
}

void workflow() {
    runtime::InterpreterSession session;
    runtime::ExecutionOptions options;
    options.maxOperations = 10000000;
    const auto submit = [&](std::string_view text, std::string_view error={}) {
        auto result = session.submit(text,{},options);
        verify(result,text,error);
        return result;
    };
    submit(R"p(
assert(abs(mpconvert(1,"mm","m")-0.001)<1e-12);
assert(abs(mpconvert(2,"kW/m^2","W/cm^2")-0.2)<1e-12);
assert(abs(mpconvert(2,"mA","A")-0.002)<1e-12);
)p");
    submit(R"(real invalid=mpconvert(1,"K","V");)","R2297");
    submit(R"(real invalid=mpconvert(1,"mm","bogus");)","R2297");

    // Positive inward flux gives a linear 60 K rise across the 2 mm plate.
    const auto source = R"p(
record grid=cadmesh(cadrectangle(0,0,2,1),0.3);
record base=mpmodel("Plate");
record m=mpcomponent(base,"part",grid,options(length_unit="mm",thickness=1,thickness_unit="mm"));
m=mpselect(m,"bulk","region");
m=mpselect(m,"hot","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"cold","boundary",options(box=[2,0,0,2,1,0]));
matrix selected=mpindices(m,"bulk");
assert(size(selected,1)==grid.cell_count && selected(1,1)==1);
record geometry_only=m;
m=mpmaterial(m,"ceramic","bulk",options(conductivity=2,conductivity_unit="W/(m*K)"));
m=mpproperty(m,"ceramic","density",2700,"kg/m^3");
m=mpfield(m,"T","heat");
m=mpboundary(m,"T","hot","flux",options(value=60000,unit="W/m^2"));
m=mpboundary(m,"T","cold","fixed",options(value=290,unit="K"));
record study=mpstudy(m,"T",options(component="part",tolerance=1e-11));
assert(base.count==0 && m.count>geometry_only.count);
record snapshot=m;
m=mpcomponent(m,"another",grid);
assert(m.count>snapshot.count);
record sol=mpsolve(study);
assert(sol.converged==1 && sol.width==1 && sol.dimension==2);
assert(abs(sol.measure-2e-9)<1e-16 && abs(sol.balance)<1e-7);
assert(size(sol.values,1)==grid.node_count && size(sol.flux,1)==grid.cell_count);
assert(abs(sol.flux(1,1)-60000)<0.1);
matrix positions=sol.points;
matrix temperature=sol.values;
for (node=1:size(positions,1)) {
    assert(abs(temperature(node,1)-(350-30000*positions(node,1)))<1e-5);
}
mpplot(sol);
)p";
    const auto result = session.runFile(source,{},options);
    verify(result,source);
    verifyPlot(result,290,350);

    const auto other = submit(R"p(
record extra=mpfield(snapshot,"Z","heat",options(type="complex",width=2));
extra=mpboundary(extra,"Z","hot","fixed",options(value=[310,15],unit="K"));
extra=mpboundary(extra,"Z","cold","fixed",options(value=[290,5],unit="K"));
record pair_result=mpsolve(mpstudy(extra,"Z"));
assert(pair_result.width==2 && size(pair_result.values,2)==2);
assert(size(sol.values,2)==1 && extra.count>snapshot.count);
mpplot(pair_result,options(coordinate=2));
)p");
    verifyPlot(other,5,15);

    for (const char* text : {
        R"(record bad=mpselect(snapshot,"wall","boundary",options(unknown=1));)",
        R"(matrix bad=mpindices(snapshot,"missing");)",
        R"(record bad=mpsolve(mpstudy(snapshot,"Z"));)",
        R"(record bad=mpsolve(mpstudy(geometry_only,"T"));)",
        R"(record bad=mpsolve(mpstudy(snapshot,"T",options(component="missing")));)",
        R"(record bad=mpsolve(mpstudy(mpboundary(snapshot,"T","hot","insulated"),"T"));)",
        R"(record bad=mpsolve(mpstudy(mpboundary(snapshot,"T","bulk","fixed",options(value=300,unit="K")),"T"));)",
        R"(mpplot(sol,options(coordinate=2));)"
    }) submit(text,"R2297");

    // Both equations use the same SI mesh. The first enforces an affine
    // temperature, the second copies it with a cross-gradient flux term.
    auto coupled=submit(R"p(
record pair=mpfield(snapshot,"copyT","heat",options(initial=290));
pair=mpboundary(pair,"copyT","cold","fixed",options(value=290,unit="K"));
pair=mpequation(pair,"copyT",options(diffusion="1",flux_x="T_x",flux_y="T_y"));
record run=mpsolve(mpstudy(pair,"T, copyT",options(coupling="one_way",max_backtracks=0)));
record copy=mpresult(run,"copyT");
record original=mpresult(copy,"T");
assert(copy.field=="copyT" && copy.source_unit=="W/m^3" && copy.coupling=="one_way");
assert(original.field=="T" && size(copy.sources,1)==grid.cell_count);
assert(size(copy.history,1)==copy.iterations+1 && copy.backtracks==0);
matrix errors=max(abs(copy.values-sol.values));
assert(errors(1)<1e-5 && abs(copy.integral)<1e-12);
mpplot(run,options(field="copyT"));
)p");
    verifyPlot(coupled,290,350);
    for (const char* text : {
        R"(record bad=mpresult(run,"missing");)",
        R"(record bad=mpstudy(pair,"T,T");)",
        R"(record bad=mpstudy(pair,"T",options(max_backtracks=65));)",
        R"(record bad=mpsolve(mpstudy(pair,"T,copyT",options(max_iterations=1001)));)",
        R"(record bad=mpstudy(pair,"T, ");)",
        R"(record bad=mpstudy(pair,"T",options(jacobian="approximate"));)",
        R"(record bad=mpsolve(mpstudy(pair,"copyT,T",options(coupling="one_way")));)",
        R"(record bad=mpsolve(mpstudy(pair,"T,copyT",options(scales=[1,2,3])));)",
        R"(record bad=mpcouple(pair,"badname","T","copyT");)",
        R"(record bad=mpequation(pair,"T",options(coordinate=0,source="1"));)",
        R"(record bad=mpsolve(mpstudy(mpequation(snapshot,"T",options(diffusion="-1")),"T"));)",
        R"(record bad=mpsolve(mpstudy(mpequation(snapshot,"T",options(source="unknown")),"T"));)",
        R"(record bad=mpsolve(mpstudy(mpequation(snapshot,"T",options(flux_z="T")),"T"));)",
        R"(record bad=mpfield(snapshot,"q","equation");)",
        R"(mpplot(run,options(field="missing"));)"
    }) submit(text,"R2297");

    // A uniform initial potential is already the exact solution of this field.
    submit(R"p(
record uniform=mpfield(snapshot,"flat","heat",options(initial=300));
uniform=mpboundary(uniform,"flat","hot","fixed",options(value=300,unit="K"));
record straight=mpsolve(mpstudy(uniform,"flat"));
assert(straight.iterations==0 && abs(straight.values(1,1)-300)<1e-8);
)p");

    // Surface points have independent state and two-node connectivity in 2D.
    const auto snapshotPlot=submit(R"p(
record tr=mpcomponent(mpmodel("Transient"),"box",grid);
tr=mpselect(tr,"all","region");
tr=mpselect(tr,"wall","boundary");
tr=mpmaterial(tr,"layer","all");
tr=mpfield(tr,"u","equation",options(unit="mol/m^3",source_unit="mol/(m^3*s)",
    capacity=1,capacity_unit="1",initial="1+0.1*x"));
tr=mpequation(tr,"u",options(diffusion="0.1"));
tr=mpfield(tr,"s","equation",options(location="boundary",selection="wall",unit="mol/m^2",
    source_unit="mol/(m^2*s)",initial=0,capacity=1,capacity_unit="1"));
tr=mpexchange(tr,"u","s","0.2*u*(1-s)-0.1*s","mol/(m^2*s)");
record time_study=mpstudy(tr,"u,s",options(type="transient",method="bdf2",
    start_time=1,end_time=1.5,step=0.1,save_every=2));
record series=mpsolve(time_study);
record skin=mpresult(series,"s");
assert(series.method=="bdf2" && series.time==1.5 && series.steps==5);
assert(skin.location=="boundary" && series.location=="region");
assert(size(skin.cells,2)==2 && size(series.cells,2)==3);
assert(size(skin.samples,2)==4 && size(series.step_iterations,1)==4);
matrix saved_times=skin.times;
assert(saved_times(1)==1 && saved_times(4)==1.5);
matrix combined=series.stored+skin.stored;
matrix defect=max(abs(combined-combined(1)));
matrix exchange_error=max(abs(series.exchange+skin.exchange));
assert(defect(1)<1e-8 && exchange_error(1)<1e-11);
mpplot(skin,options(field="u",frame=1));
)p");
    verifyPlot(snapshotPlot,1,1.2);
    const auto edges=submit(R"(mpplot(series,options(field="s",frame=4));)");
    expect(!edges.figureActions.empty() && edges.figureActions.back().mesh &&
           !edges.figureActions.back().mesh->segments.empty(),"Expected independent 2D boundary segments.");
    submit(R"p(
record vec=mpfield(geometry_only,"q","equation",options(type="vector",width=2,unit="1",
    source_unit="1/s",capacity=1,capacity_unit="1",initial=[1,2]));
vec=mpmaterial(vec,"film","bulk");
vec=mpequation(vec,"q",options(diffusion="0"));
vec=mpequation(vec,"q",options(coordinate=2,source="q_1"));
record vec_run=mpsolve(mpstudy(vec,"q",options(type="transient",end_time=1,step=0.25,
    absolute_tolerance=1e-20)));
matrix states=vec_run.samples;
assert(size(states,2)==10 && states(1,1)==1 && states(1,2)==2 && abs(states(1,10)-3)<1e-9);
)p");
    for (const char* text:{
        R"(mpplot(series,options(frame=0));)",
        R"(mpplot(series,options(frame=5));)",
        R"(mpplot(sol,options(frame=1));)",
        R"(record bad=mpstudy(tr,"u,s",options(step=0.1));)",
        R"(record bad=mpstudy(tr,"u,s",options(type="transient",end_time=1));)",
        R"(record bad=mpstudy(tr,"u,s",options(type="transient",end_time=1,step=0));)",
        R"(record bad=mpstudy(tr,"u,s",options(type="transient",end_time=1,step=1,method="other"));)",
        R"(record bad=mpstudy(tr,"u,s",options(type="transient",end_time=1,step=1,coupling="one_way"));)",
        R"(record bad=mpsolve(mpstudy(tr,"u,s",options(type="transient",end_time=1,step=0.1,max_steps=3)));)",
        R"(record bad=mpsolve(mpstudy(tr,"u",options(type="transient",end_time=1,step=0.1)));)",
        R"(record bad=mpsolve(mpstudy(tr,"u,s"));)",
        R"(record bad=mpsolve(mpstudy(snapshot,"T",options(type="transient",end_time=1,step=0.1)));)"
    }) submit(text,"R2297");

    // Neither appending a second component nor failed updates mutate an existing study.
    submit(R"p(
record repeated=mpsolve(study);
record earlier=mpsolve(mpstudy(m,"T",options(component="part",tolerance=1e-11)));
assert(repeated.values==sol.values && earlier.values==sol.values);
)p");
}

// Two unit squares of thickness 0.5 m. Keep vertex order independent of
// the mesher: the first triangle visits 3,2,5, not the first three rows.
void domainObservables() {
    runtime::InterpreterSession session;
    const auto submit = [&](std::string_view text, std::string_view error={}) {
        verify(session.submit(text),text,error);
    };
    submit(R"p(
record panel=options(format="PentarnionCADMesh-v1",
    vertices=[200,0;100,0;0,0;200,100;100,100;0,100],
    cells=[3,2,5;3,5,6;2,1,4;2,4,5],regions=[1;1;2;2],
    quality=[0.86;0.86;0.86;0.86],interfaces=[2,5,4],
    boundary=[6,3,1;1,4,2;3,2,3;2,1,3;4,5,3;5,6,3]);
record base=mpcomponent(mpmodel("Layers"),"slab",panel,
    options(length_unit="cm",thickness=500,thickness_unit="mm"));
base=mpselect(base,"bulk","region");
base=mpselect(base,"left","region",options(tags=1));
base=mpselect(base,"right","region",options(tags=2));
base=mpselect(base,"joint","interface");
base=mpselect(base,"hot","boundary",options(tags=1));
base=mpselect(base,"cold","boundary",options(tags=2));
base=mpmaterial(base,"solid","bulk",options(conductivity=2,conductivity_unit="W/(m*K)"));

% Perfect thermal contact gives 330 - 20*x K throughout the plate.
record plate=mpfield(base,"T","heat",options(selection="bulk"));
plate=mpboundary(plate,"T","hot","fixed",options(value=330,unit="K"));
plate=mpboundary(plate,"T","cold","fixed",options(value=290,unit="K"));
record legacy=mpsolve(mpstudy(plate,"T"));
record by_domain=mpsolve(mpstudy(plate,"T",options(type="domains")));
matrix probes=[1.75,0.25;0,0;0.25,0.75;1,0.5];
assert(legacy.coupling=="linear");
matrix old_values=mpprobe(legacy,probes);
matrix new_values=mpprobe(by_domain,probes);
matrix one_point=mpprobe(legacy,[0.25;0.75]);
assert(size(old_values,1)==1 && size(old_values,2)==4);
assert(abs(one_point(1)-325)<1e-7);
assert(norm(old_values-[295,330,325,310])<1e-7 && norm(new_values-old_values)<1e-7);
assert(abs(mpintegrate(legacy)-310)<1e-7 && abs(mpaverage(legacy)-310)<1e-7);
assert(abs(mpflux(legacy,"hot")+20)<1e-7 && abs(mpflux(legacy,"cold")-20)<1e-7);
assert(norm(mptrace(legacy,"joint")-[310;310])<1e-7);
)p");

    // A finite contact conductance halves the heat rate. Uniform heating
    // raises both layers by 2 K/s, preserving the 20 K contact jump.
    submit(R"p(
record layers=mpparameter(base,"hjoint",1000,"mW/(m^2*K)");
layers=mpfield(layers,"Ta","heat",options(selection="left",initial="330-10*x",
    capacity=1,capacity_unit="J/(m^3*K)"));
layers=mpfield(layers,"Tb","heat",options(selection="right",initial="310-10*x",
    capacity=1,capacity_unit="J/(m^3*K)"));
layers=mpequation(layers,"Ta",options(source="2"));
layers=mpequation(layers,"Tb",options(source="2"));
layers=mpboundary(layers,"Ta","hot","fixed",options(value="330+2*t",unit="K"));
layers=mpboundary(layers,"Tb","cold","fixed",options(value="290+2*t",unit="K"));
record linked=mptransfer(layers,"joint","Ta","Tb","hjoint*(Ta-Tb)","W/m^2");
record timeset=options(type="transient",domains=1,method="bdf2",step=0.25,end_time=1,
    save_every=2,absolute_tolerance=1e-10);
record first=mpsolve(mpstudy(linked,"Ta,Tb",timeset));
record second=mpresult(first,"Tb");
matrix history=mpprobe(second,[1.75,0.1;1,0.8]);
assert(size(history,1)==3 && size(history,2)==2);
assert(norm(history(:,1)-[292.5;293.5;294.5])<1e-7);
assert(norm(history(:,2)-[300;301;302])<1e-7);
assert(norm(mptrace(first,"joint",options(frame=2))-[321;321])<1e-7);
assert(norm(mpjump(second,"Ta","Tb","joint",options(frame=1))-[20;20])<1e-7);
assert(norm(mpjump(first,"Tb","Ta","joint")+[20;20])<1e-7);
assert(abs(mpflux(first,"joint")-10)<1e-7 && abs(mpflux(second,"joint")+10)<1e-7);
assert(abs(mpintegrate(first,options(frame=1))-162.5)<1e-7);
assert(abs(mpaverage(second,options(frame=2))-296)<1e-7);
assert(abs(mpbalance(first))<1e-7 && abs(mpbalance(second))<1e-7);
)p");

    // The two kinetic states live only on the interface. The differential
    // state is affine in y and t, and the algebraic constraint holds at nodes.
    submit(R"p(
record gate=mpfield(base,"g","equation",options(location="interface",selection="joint",
    initial="0.5*y",unit="1",source_unit="1/s",capacity=1,capacity_unit="1"));
gate=mpfield(gate,"a","equation",options(location="interface",selection="joint",
    initial="0.25*y*y",unit="1",source_unit="1"));
gate=mpkinetics(gate,"g","0.25");
record system_model=mpkinetics(gate,"a","a-g*g",options(algebraic=1));
record state=mpsolve(mpstudy(system_model,"g,a",timeset));
record square_state=mpresult(state,"a");
matrix histories=mpprobe(state,[1,0.8;1,0.2]);
assert(state.location=="interface" && size(state.cells,2)==2);
assert(norm(histories(:,1)-[0.4;0.525;0.65])<1e-8);
assert(norm(histories(:,2)-[0.1;0.225;0.35])<1e-8);
assert(norm(square_state.values-state.values.*state.values)<1e-8);
assert(abs(mpintegrate(state)-0.25)<1e-8 && abs(mpaverage(state)-0.5)<1e-8);
)p");

    // Check the high-level interfaces against exact solutions on the
    // original cm mesh. A 2 V drop drives 1 A through a 0.5 m^2 section.
    submit(R"p(
native function real sigma(real x) { return 2+0*x; }
native function real consume(real A) { return A; }
record electric=mpphysics(base,"electric_currents","V",options(conductivity=@sigma));
electric=mpboundary(electric,"V","hot","fixed",options(value=2,unit="V"));
electric=mpboundary(electric,"V","cold","fixed",options(value=0,unit="V"));
electric=mpphysics(electric,"heat_transfer","temp");
electric=mpboundary(electric,"temp","hot","fixed",options(value=300,unit="K"));
electric=mpboundary(electric,"temp","cold","fixed",options(value=300,unit="K"));
electric=mpcouple(electric,"joule_heating","V","temp");
record power=mpsolve(mpstudy(electric,"temp,V"));
assert(abs(power.joule_power-2)<1e-8 && abs(power.joule_bulk-2)<1e-8);
assert(power.joule_contact==0 && abs(power.balance)<1e-8);
assert(mpresult(power,"V").joule_power==0);
record chemistry=mpphysics(base,"chemical_reaction","A",options(initial=1));
chemistry=mpphysics(chemistry,"chemical_reaction","B");
record batch=mpreaction(chemistry,"A,B",[-1;1],@consume,"mol/(m^3*s)");
record one_step=mpsolve(mpstudy(batch,"B,A",options(type="transient",end_time=1,step=1)));
assert(abs(mpaverage(one_step)-0.5)<1e-8 && abs(mpaverage(mpresult(one_step,"A"))-0.5)<1e-8);
)p");
    for (const char* text : {
        R"(record bad=mpsolve(mpstudy(mpphysics(base,"unknown","X"),"X"));)",
        R"(record bad=mpsolve(mpstudy(mpphysics(base,"heat_transfer","X",options(typo=1)),"X"));)",
        R"(record bad=mpsolve(mpstudy(mpphysics(base,"transport_diluted_species","X"),"X"));)",
        R"(record bad=mpsolve(mpstudy(mpphysics(base,"electrostatics","X",options(permittivity=0)),"X"));)",
        R"(record bad=mpsolve(mpstudy(batch,"A",timeset));)",
        R"(record bad=mpreaction(chemistry,"A,B",[-1,1,0],"A","mol/m^3/s");)",
        R"(record bad=mpsolve(mpstudy(mpreaction(chemistry,"A,B",[-1,1],"A","K/s"),"A,B",timeset));)"
    }) submit(text,"R2297");
    for (const char* text : {
        R"(record bad=mpstudy(base,"T",options(domains=2));)",
        R"(record bad=mpparameter(base,"bad",1,"bogus");)",
        R"(record bad=mpkinetics(gate,"a","a",options(algebraic=2));)",
        R"(record bad=mpsolve(mpstudy(mpkinetics(gate,"a","a-g",options(algebraic=1)),"g,a",timeset));)",
        R"(record bad=mpsolve(mpstudy(linked,"Ta",timeset));)",
        R"(record bad=mpsolve(mpstudy(mptransfer(layers,"joint","Ta","Tb","Ta-Tb","A/m^2"),"Ta,Tb",timeset));)",
        R"(record bad=mpsolve(mpstudy(mptransfer(layers,"bulk","Ta","Tb","Ta-Tb","W/m^2"),"Ta,Tb",timeset));)",
        R"(matrix bad=mpprobe(legacy,[100,50]);)",
        R"(matrix bad=mpprobe(first,[0,0;1.5,0.5]);)",
        R"(matrix bad=mpprobe(state,[0.99,0.5]);)",
        R"(matrix bad=mpprobe(second,[1,0,0]);)",
        R"(matrix bad=mptrace(first,"cold");)",
        R"(matrix bad=mptrace(first,"joint",options(frame=4));)",
        R"(matrix bad=mpjump(first,"Ta","Tb","hot");)",
        R"(matrix bad=mpjump(first,"Ta","Ta","joint");)",
        R"(real bad=mpintegrate(first,options(frame=0));)",
        R"(real bad=mpaverage(legacy,options(frame=1));)",
        R"(real bad=mpflux(legacy,"joint");)",
        R"(real bad=mpflux(first,"bulk");)"
    }) submit(text,"R2297");
    // The mesh has volume 1 m^3. An insulated pulse with capacity 1
    // deposits exactly 1 J before the switch, including on restart.
    submit(R"p(
record active=mpparameter(base,"power",2,"W/m^3");
active=mpparameter(active,"factor",1,"1");
active=mpphysics(active,"heat_transfer","Temp",options(conductivity=1,capacity=1,initial=300,source="factor*power"));
active=mpevent(active,"stop",options(time=0.5,parameter="power",value=0));
record pulse_study=mpstudy(active,"Temp",options(type="transient",method="bdf",
    end_time=0.5,rtol=1e-8,atol=1e-9,max_iterations=9,max_ic_iterations=18,output_times=[0.1,0.35]));
record pulse=mpsolve(pulse_study);
assert(numel(pulse.times)==4 && abs(pulse.times(3)-0.35)<1e-12);
assert(abs(mpaverage(pulse)-301)<1e-6 && pulse.events==1 && pulse.event_indices(1)==1);
assert(numel(pulse.timesteps)==pulse.steps && numel(pulse.orders)==pulse.steps);
assert(numel(pulse.iterations_per_step)==pulse.steps && numel(pulse.errors)==pulse.steps);
record paired=mpsweep(active,"power,factor",[2,1;4,2],pulse_study,options(mode="paired"));
record grid_sweep=mpsweep(active,"power,factor",[2,1;4,2],pulse_study);
assert(size(paired.table,1)==2 && abs(paired.table(2,1)-304)<1e-5);
assert(size(grid_sweep.parameters,1)==4 && grid_sweep.attempts==4);
assert(abs(mpaverage(mpsolve(pulse_study))-301)<1e-6);

% Limit Newton to three iterations so the step from 1 to 4 needs
% intermediate points. These must stay out of the results table.
record kinetics=mpparameter(base,"source_rate",1,"mol/(m^3*s)");
kinetics=mpphysics(kinetics,"chemical_reaction","C",options(diffusivity=0.1,
    source="source_rate-C*C",initial=1));
record branch=mpstudy(kinetics,"C",options(type="domains",max_iterations=3,
    tolerance=1e-5,absolute_tolerance=1e-9));
record branch_points=mpsweep(kinetics,"source_rate",[1,4],branch,options(continuation=true));
assert(branch_points.bisections>0 && branch_points.attempts==2+2*branch_points.bisections);
assert(size(branch_points.table,1)==2 && abs(branch_points.table(2,1)-2)<1e-5);
assert(abs(mpaverage(mpsolve(branch))-1)<1e-8);

% The same solution is affine in metres after uniform refinement.
record levels=mpconvergence(mpstudy(plate,"T"),options(quantity="flux",boundary="cold",
    min_levels=3,levels=3));
assert(levels.spatial_converged==1 && levels.spatial_status=="tolerance_reached");
assert(levels.spatial_levels==3 && levels.spatial_field=="T" && levels.spatial_quantity=="flux");
assert(size(levels.spatial_history,2)==9 && levels.spatial_history(3,2)==64);
assert(abs(levels.spatial_history(3,4)-20)<1e-7 && levels.field_changes(3,1)<1e-8);
assert(levels.field_rms(3,1)<1e-7 && numel(levels.rate_valid)==3);
assert(size(levels.mesh.cells,1)==64 && size(levels.mesh.interfaces,1)==4);
assert(abs(levels.mesh.measure-20000)<1e-7 && levels.mesh.min_quality>0);
assert(numel(levels.marking_scores)==64 && numel(levels.indicators)==64);
assert(numel(levels.jump_indicators)==64 && numel(levels.recovery_indicators)==64);
assert(norm(levels.residual_indicators)<1e-8 && norm(mpprobe(levels,probes)-old_values)<1e-7);
assert(abs(mpaverage(levels)-310)<1e-7 && abs(mpflux(levels,"cold")-20)<1e-7);
record stop_early=mpsolve(mpstudy(plate,"T"),options(spatial_adaptive=true,max_elements=4));
assert(stop_early.spatial_converged==0 && stop_early.spatial_levels==1);
assert(stop_early.spatial_status=="element_limit" && abs(mpaverage(stop_early)-310)<1e-7);
record replay=mpsolve(pulse_study,options(spatial_adaptive=true,indicator="residual",
    indicator_fields="Temp",mark_fraction=0.3,max_refinements=1));
assert(replay.events==1 && abs(mpaverage(replay)-301)<1e-6 && replay.spatial_levels==2);
assert(numel(replay.times)==4 && replay.spatial_history(2,2)>4);
record original=mpsolve(mpstudy(plate,"T"),options(spatial_adaptive=false));
assert(original.coupling=="linear" && size(original.cells,1)==4);
record quadratic=mpsolve(mpstudy(plate,"T",options(order=2,quadrature=6)));
assert(quadratic.order==2 && quadratic.field_orders(1)==2 && quadratic.dofs==15);
assert(quadratic.geometry_order==1 && numel(quadratic.element_orders)==4);
assert(size(quadratic.face_flux,2)==3 && norm(mpprobe(quadratic,probes)-old_values)<1e-7);
assert(abs(mpaverage(quadratic)-310)<1e-7 && abs(mpflux(quadratic,"cold")-20)<1e-7);
assert(abs(mpflux(quadratic,"hot")+20)<1e-7);
record estimate=mpconvergence(mpstudy(plate,"T"),options(refinement="hp",quantity="mean",indicator="goal"));
assert(size(estimate.hp_history,2)==6 && abs(estimate.hp_history(1,6))<1e-7);
assert(numel(estimate.goal_indicators)==size(estimate.mesh.cells,1));
record evolving=mpsolve(mpstudy(active,"Temp",options(type="transient",method="bdf",end_time=0.75,
    output_times=[0,0.25,0.5,0.75],adapt_times=[0.25,0.5],order=2)));
assert(evolving.events==1 && numel(evolving.times)==4 && size(evolving.adapt_history,1)==2);
assert(evolving.adapt_history(1,4)==15 && evolving.adapt_history(2,5)==evolving.dofs);
matrix saved_mesh_values=mpprobe(evolving,[1,0.5]);
assert(abs(saved_mesh_values(2)-300.5)<1e-6 && abs(saved_mesh_values(4)-301)<1e-6);
mpplot(quadratic);
mpplot(levels,options(quantity="spatial_error"));

)p");
    for (const std::string q:{"error","order","iterations","timestep"}) {
        const auto code="mpplot(pulse,options(quantity=\""+q+"\"));";
        auto result=session.submit(code);
        verify(result,code);
        expect(std::any_of(result.figureActions.begin(),result.figureActions.end(),[](const auto& a) {
            return a.kind==runtime::FigureActionKind::Plot && a.curves.size()==1 && !a.curves[0].points.empty();
        }),"Missing adaptive diagnostic curve for "+q);
    }
    const std::string plot=R"(mpplot(levels,options(quantity="convergence"));)";
    auto chart=session.submit(plot);
    verify(chart,plot);
    expect(std::any_of(chart.figureActions.begin(),chart.figureActions.end(),[](const auto& action) {
        return action.kind==runtime::FigureActionKind::Plot && action.curves.size()==1 &&
               action.curves.front().points.size()==3 && action.curves.front().points.back()[0]==64;
    }),"Expected a convergence curve against the cell count.");
    runtime::ExecutionOptions io;
    io.dataDirectory=std::filesystem::temp_directory_path()/
        ("mp-restart-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    expect(std::filesystem::create_directory(io.dataDirectory),"Cannot create temporary checkpoint directory.");
    const auto checkpoint=[&](std::string_view code,std::string_view expected={}) {
        verify(session.submit(code,{},io),code,expected);
    };
    checkpoint(R"(mpsave(pulse,"test.mpstate");)");
    checkpoint(R"(mpsave(pulse,"test.mpstate");)","R2297");
    checkpoint(R"p(
record saved=mpload("test.mpstate");
record again=mpresume(saved,options(end_time=1,output_times=[0.5,0.6,1]));
assert(again.events==0 && numel(again.times)==3 && abs(mpaverage(again)-301)<1e-6);
)p");
    const auto path=io.dataDirectory/"test.mpstate";
    std::filesystem::resize_file(path,13);
    checkpoint(R"(record corrupt=mpload("test.mpstate");)","R2297");
    std::filesystem::remove(path);
    checkpoint(R"p(
mpsave(replay,"refined.mpstate");
record resumed=mpresume(mpload("refined.mpstate"),options(end_time=1,output_times=[0.5,1]));
assert(resumed.events==0 && abs(mpaverage(resumed)-301)<1e-6);
assert(size(resumed.cells,1)==size(replay.cells,1));
)p");
    std::filesystem::remove(io.dataDirectory/"refined.mpstate");
    checkpoint(R"p(
mpsave(evolving,"evolving.mpstate");
record after_mesh=mpresume(mpload("evolving.mpstate"),options(end_time=1,output_times=[0.75,1]));
assert(after_mesh.events==0 && abs(mpaverage(after_mesh)-301)<1e-6);
assert(after_mesh.dofs==evolving.dofs && after_mesh.order==2);
)p");
    std::filesystem::remove(io.dataDirectory/"evolving.mpstate");
    std::filesystem::remove(io.dataDirectory);
    for (const char* text : {
        R"(record bad=mpstudy(active,"Temp",options(type="transient",adaptive=true,end_time=1,tolerance=0.01));)",
        R"(record bad=mpstudy(active,"Temp",options(type="transient",adaptive=true,end_time=1,max_ic_iterations=0));)",
        R"(record bad=mpstudy(active,"Temp",options(type="transient",adaptive=true,end_time=1,max_iterations=1001));)",
        R"(record bad=mpsolve(mpstudy(active,"Temp",options(type="transient",adaptive=true,end_time=1,atol=[1,2,3,4,5,6])));)",
        R"(record bad=mpresume(pulse,options(end_time=0.3));)",
        R"(record bad=mpstudy(active,"Temp",options(type="transient",method="bdf",end_time=1,step=1));)",
        R"(record bad=mpsolve(mpstudy(active,"Temp",options(type="transient",end_time=1,step=0.1)));)",
        R"(record bad=mpsolve(mpstudy(active,"Temp",options(type="transient",method="bdf",end_time=1,output_times=[0.5,0.4])));)",
        R"(record bad=mpsolve(mpstudy(active,"Temp",options(type="transient",adaptive=true,end_time=1,rtol=-1)));)",
        R"(record bad=mpsweep(kinetics,"source_rate",[1,4],branch,options(continuation=true,max_bisections=0));)",
        R"(record bad=mpsweep(active,"missing",[1,2],pulse_study);)",
        R"(record bad=mpsweep(active,"power",[1,2],pulse_study,options(continuation=true));)",
        R"(record bad=mpsweep(active,"power",[1,2],pulse_study,options(max_points=1));)",
        R"(record bad=mpsweep(base,"power",[1,2],pulse_study);)",
        R"(record bad=mpstudy(plate,"T",options(order=3));)",
        R"(record bad=mpstudy(plate,"T",options(order=1,orders=[1,2]));)",
        R"(record bad=mpstudy(plate,"T",options(quadrature=3));)",
        R"(record bad=mpstudy(plate,"T",options(adapt_times=[0.2,0.5]));)",
        R"(record bad=mpsolve(mpstudy(active,"Temp",options(type="transient",method="bdf",end_time=1,adapt_times=[0.5,0.5])));)",
        R"(record bad=mpconvergence(pulse_study,options(indicator="goal",quantity="mean"));)",
        R"(record bad=mpconvergence(mpstudy(plate,"T"),options(indicator="goal",quantity="maximum"));)",
        R"(record bad=mpconvergence(pulse_study,options(levels=1));)",
        R"(record bad=mpconvergence(pulse_study,options(levels=3,max_refinements=2));)",
        R"(record bad=mpconvergence(pulse_study,options(max_work=1));)",
        R"(record bad=mpsolve(pulse_study,options(indicator="anything"));)",
        R"(record bad=mpsolve(pulse_study,options(coordinate=2));)",
        R"(record bad=mpsolve(pulse_study,options(spatial_rtol=-1));)",
        R"(record bad=mpsolve(pulse_study,options(unknown_setting=1));)",
        R"(record bad=mpsolve(pulse_study,options(spatial_adaptive=true,refinement="uniform"));)",
        R"(mpplot(pulse,options(quantity="spatial_error"));)",
        R"(mpplot(pulse,options(quantity="missing"));)"
    }) submit(text,"R2297");
}
} // namespace

int main() {
    try {
        frontend();
        workflow();
        solidMechanics();
        fluidDynamics();
        weakStudies();
        cellularStudies();
        movingStudies();
        domainObservables();
        std::cout << checks << " multiphysics language checks passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
