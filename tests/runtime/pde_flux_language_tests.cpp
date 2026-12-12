#include "runtime/interpreter.hpp"
#include <atomic>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

namespace {
using namespace std::chrono_literals;
namespace runtime = penta::runtime;
using Clock = std::chrono::steady_clock;

int checks = 0;
int failures = 0;

void expect(bool condition, const char* description) {
    ++checks;
    if (condition) return;
    ++failures;
    std::cerr << "FAIL: " << description << '\n';
}

void diagnostics(const runtime::ExecutionResult& result) {
    for (const auto& item : result.analysis.diagnostics)
        std::cerr << item.code << " @" << item.span.offset << ": " << item.message << '\n';
    for (const auto& item : result.runtimeDiagnostics)
        std::cerr << item.code << " @" << item.span.offset << ": " << item.message << '\n';
}

void run(const std::string& code, const runtime::ExecutionOptions& options, const char* description) {
    const auto result = runtime::execute(code, {}, options);
    expect(result.ok(), description);
    if (!result.ok()) diagnostics(result);
}

void reject(const std::string& code, const runtime::ExecutionOptions& options, const char* description) {
    const auto result = runtime::execute(code, {}, options);
    expect(!result.ok() && result.status != runtime::ExecutionStatus::Cancelled, description);
}

const std::string advection = R"PENTA(
native function real transport(real t,real s,real n,real u,real velocity) {
    return n*velocity*u;
}
)PENTA";

const std::string scalarChecks = R"PENTA(
native function real stationary(real t,real s,real n,real u) {
    return n*(1+t);
}
native function real prescribed_face_flux(real t,real s,real n,real u,real frequency) {
    return n*(1+t)*cos(frequency*s);
}

matrix faces=linspace(0,1,33);
matrix u0=1.25*ones(1,32);
record fixed=pdeflux(transport,faces,u0,options(times=[0,.037,.15],speed=1,cfl=.4,
    parameters=options(velocity=1)));
matrix history=fixed.fields.u.coefficients;
assert(norm(history(1,:)-u0,"fro")==0);
assert(norm(history(3,:)-u0,"fro")<1e-13);
assert(size(history,2)==32);
assert(fixed.steps>0 && fixed.min_dt>0 && fixed.max_dt<=.4/32+1e-14);
assert(fixed.max_cfl<=.4+1e-14);
matrix samples=fixed.t;
matrix centres=fixed.x;
assert(numel(samples)==3 && samples(2)==.037 && samples(3)==.15);
assert(numel(centres)==32 && abs(centres(1)-.5/32)<1e-15 && abs(centres(32)-31.5/32)<1e-15);

matrix aligned_faces=linspace(0,1,65);
record aligned=pdeflux(transport,aligned_faces,ones(1,64),options(times=[0,.25],speed=1,cfl=.4,
    parameters=options(velocity=1)));
assert(aligned.steps==40 && aligned.min_dt>.0062 && aligned.max_cfl<.4000000000002);

matrix frozen=[.25,1,-1,.125];
record zero_speed=pdeflux(stationary,[0,.25,.5,.75,1],transpose(frozen),
    options(times=[.12,.2,.45],speed=0,cfl=.4,order=2));
matrix stopped=zero_speed.fields.u.coefficients;
assert(norm(stopped(3,:)-frozen,"fro")<1e-14);
assert(zero_speed.steps==2 && zero_speed.max_cfl==0);

real frequency=2*acos(-1.0);
record prescribed=pdeflux(prescribed_face_flux,faces,zeros(1,32),
    options(times=[.12,.2,.45],speed=0,cfl=.4,order=2,parameters=options(frequency=frequency)));
matrix prescribed_history=prescribed.fields.u.coefficients;
matrix face_profile=cos(frequency*faces);
real integrated_time=(.45-.12)+.5*(.45^2-.12^2);
matrix exact_forcing=-32*integrated_time*(face_profile(2:end)-face_profile(1:end-1));
assert(norm(prescribed_history(end,:)-exact_forcing,"fro")<2e-12);

function real periodic_error(integer cells,real velocity,integer order) {
    real pi=acos(-1.0);
    real final_t=.25;
    matrix edges=linspace(0,1,cells+1);
    matrix x=(edges(1:end-1)+edges(2:end))/2;
    real average_scale=sin(pi/cells)/(pi/cells);
    matrix initial=average_scale*sin((2*pi)*x);
    matrix expected=average_scale*sin((2*pi)*(x-final_t*velocity));
    matrix reversed=average_scale*sin((2*pi)*(x+final_t*velocity));
    record result=pdeflux(transport,edges,options(u=initial),options(times=[0,.073,final_t],
        speed=1,cfl=.4,order=order,parameters=options(velocity=velocity)));
    matrix values=result.fields.u.coefficients;
    matrix drift=result.fields.u.conservation_drift;
    matrix initial_absolute=result.fields.u.initial_integral_absolute;
    assert(norm(drift,"fro")<2e-13*norm(initial_absolute,"fro"));
    assert(norm(values(end,:)-reversed,"fro")>sqrt(cells));
    return norm(values(end,:)-expected,"fro")/sqrt(cells);
}

real first_coarse=periodic_error(32,1,1);
real first_fine=periodic_error(64,1,1);
real second_coarse=periodic_error(32,1,2);
real second_fine=periodic_error(64,1,2);
real negative=periodic_error(64,-1,2);
assert(first_fine<.7*first_coarse);
assert(second_fine<.5*second_coarse);
assert(second_fine<.25*first_fine);
assert(abs(second_fine-negative)<1e-12);
)PENTA";

const std::string orderedChecks = R"PENTA(
algebra C=builtin_algebra("clifford",options(p=3,q=0));
algebra K=builtin_algebra("clifford",options(p=2,q=1));
native function element<C> left_flux(real t,real s,real n,element<C> q) {
    return n*(C.e1*q);
}
native function element<C> right_flux(real t,real s,real n,element<C> q) {
    return n*(q*C.e1);
}
native function [element<C> fq,element<K> fw] pair_flux(real t,real s,real n,element<C> q,element<K> w) {
    return n*(C.e1*q),n*w;
}

real pi=acos(-1.0);
real shift=.125;
matrix faces=linspace(0,1,65);
matrix centres=(faces(1:end-1)+faces(2:end))/2;
real average_scale=sin(pi/64)/(pi/64);
matrix initial=average_scale*sin(2*pi*centres);
record config=options(times=[0,.031,shift],speed=1,cfl=.4,order=2);
record left=pdeflux(left_flux,faces,initial*C.e2,config);
record right=pdeflux(right_flux,faces,options(q=initial*C.e2),config);
record pair=pdeflux(pair_flux,faces,options(w=(.25+initial)*K.e1,q=initial*C.e2),config);
matrix L=left.fields.q.coefficients;
matrix R=right.fields.q.coefficients;
matrix P=pair.fields.q.coefficients;
matrix W=pair.fields.w.coefficients;
assert(size(L,2)==512 && size(W,2)==512);
assert(left.fields.q.algebra_hash==algebra_info(C).hash);
assert(pair.fields.w.algebra_hash==algebra_info(K).hash);
assert(left.fields.q.basis_labels=="one,e1,e2,e12,e3,e13,e23,e123");
assert(norm(L-P,"fro")<1e-12);

matrix shifted_right=average_scale*sin(2*pi*(centres-shift));
matrix shifted_left=average_scale*sin(2*pi*(centres+shift));
matrix reference_e2=(shifted_right+shifted_left)/2;
matrix reference_e12=(shifted_right-shifted_left)/2;
assert(norm(L(end,3:8:512)-reference_e2,"fro")/8<.012);
assert(norm(R(end,3:8:512)-reference_e2,"fro")/8<.012);
assert(norm(L(end,4:8:512)-reference_e12,"fro")/8<.012);
assert(norm(R(end,4:8:512)+reference_e12,"fro")/8<.012);
assert(norm(L(end,4:8:512)+R(end,4:8:512),"fro")<1e-12);
assert(norm(L(end,4:8:512),"fro")>2);
assert(norm(W(end,2:8:512)-.25-shifted_right,"fro")/8<.012);
assert(norm(L(end,5:8:512),"fro")+norm(R(end,5:8:512),"fro")<1e-13);
assert(norm(left.fields.q.conservation_drift,"fro")<2e-13);
assert(norm(right.fields.q.conservation_drift,"fro")<2e-13);
assert(norm(pair.fields.w.conservation_drift,"fro")<2e-13);
)PENTA";

const std::string nonlinearChecks = R"PENTA(
native function real burgers(real t,real s,real n,real u) {
    return n*.5*u*u;
}
real pi=acos(-1.0);
real tau=.15;
matrix faces=linspace(0,1,65);
matrix centre=(faces(1:end-1)+faces(2:end))/2;
real averaged_amplitude=.3*sin(pi/64)/(pi/64);
matrix initial=.4+averaged_amplitude*sin((2*pi)*centre);
record result=pdeflux(burgers,faces,initial,options(times=[0,.08,tau],speed=1,cfl=.4,order=2));
matrix history=result.fields.u.coefficients;
matrix expected=zeros(1,64);
real quadrature_offset=1/(128*sqrt(3));
for (cell=1:64) {
    for (node=1:2) {
        real x=centre(cell)+(2*node-3)*quadrature_offset;
        real foot=x;
        for (iteration=1:20) {
            foot=x-tau*(.4+.3*sin(2*pi*foot));
        }
        expected(cell)=expected(cell)+.5*(.4+.3*sin(2*pi*foot));
    }
}
assert(norm(history(end,:)-initial,"fro")>.3);
assert(norm(history(end,:)-expected,"fro")/8<.004);
assert(norm(result.fields.u.conservation_drift,"fro")<2e-13);
)PENTA";

const std::string planarCallback = R"PENTA(
native function real transport_plane(real t,real x,real y,real normal_x,real normal_y,
                                    real u,real velocity_x,real velocity_y) {
    return (normal_x*velocity_x+normal_y*velocity_y)*u;
}
)PENTA";

const std::string planarChecks = R"PENTA(
matrix x_faces=linspace(0,1,9);
matrix y_faces=linspace(-.5,1,6);
matrix sample_times=[0,.02,.05];
matrix x_initial=[1,.5,-1,.25,2,.125,0,1.25];
matrix y_initial=[2;.75;-1.5;0;1.25];
record x_plane=pdeflux(transport_plane,x_faces,y_faces,ones(5,1)*x_initial,
    options(times=sample_times,speed=1,cfl=.4,parameters=options(velocity_x=1,velocity_y=0)));
record y_plane=pdeflux(transport_plane,x_faces,y_faces,options(u=y_initial*ones(1,8)),
    options(times=sample_times,speed=1,cfl=.4,parameters=options(velocity_x=0,velocity_y=-.75)));
record x_line=pdeflux(transport,x_faces,x_initial,
    options(times=sample_times,speed=1,cfl=.4,parameters=options(velocity=1)));
record y_line=pdeflux(transport,y_faces,y_initial,
    options(times=sample_times,speed=1,cfl=.4,parameters=options(velocity=-.75)));
matrix x_planar=x_plane.fields.u.coefficients;
matrix y_planar=y_plane.fields.u.coefficients;
matrix x_reference=x_line.fields.u.coefficients;
matrix y_reference=y_line.fields.u.coefficients;
assert(x_plane.format=="PDEFlux2-v1" && x_plane.dimension==2 && x_line.dimension==1);
assert(x_plane.nx==8 && x_plane.ny==5 && x_plane.nodes==40);
assert(x_plane.fields.u.value_layout=="sample_y_rows_x_coordinates");
assert(norm(x_plane.x_faces-x_faces,"fro")==0 && norm(x_plane.y_faces-y_faces,"fro")==0);
assert(abs(x_plane.dx-.125)<1e-15 && abs(x_plane.dy-.3)<1e-15);
matrix x_centres=x_plane.x;
matrix y_centres=x_plane.y;
assert(abs(x_centres(1)-.0625)<1e-15 && abs(y_centres(1)+.35)<1e-15);
assert(size(x_planar,1)==15 && size(x_planar,2)==8);
assert(x_plane.max_cfl<=.4+1e-14 && y_plane.max_cfl<=.4+1e-14);
assert(norm(x_plane.fields.u.conservation_drift,"fro")<1e-13);
assert(norm(y_plane.fields.u.conservation_drift,"fro")<1e-13);
assert(abs(norm(x_plane.fields.u.initial_integral,"fro")-.7734375)<1e-13);
for (row_index=1:5) {
    assert(norm(x_planar(row_index:5:15,:)-x_reference,"fro")<1e-12);
    for (column_index=1:8) {
        assert(norm(y_planar(row_index:5:15,column_index)-y_reference(:,row_index),"fro")<1e-12);
    }
}

algebra C=builtin_algebra("clifford",options(p=3,q=0));
native function [element<C> flux_D,real flux_h] frozen_plane(real t,real x,real y,
                                              real normal_x,real normal_y,element<C> D,real h) {
    return 0*D,0*h;
}
matrix<C,2,3> initial_D=[C.e1,2*C.e2,3*C.e13; 4*C.e12,5*C.e3,6*C.e123];
matrix initial_h=[11,12,13;21,22,23];
record mixed=pdeflux(frozen_plane,[0,1,2,3],[0,2,4],options(h=initial_h,D=initial_D),
    options(times=[0,.05],speed=0));
matrix D_coefficients=mixed.fields.D.coefficients;
matrix h_coefficients=mixed.fields.h.coefficients;
assert(mixed.fields.D.algebra_hash==algebra_info(C).hash);
assert(mixed.fields.D.components==8 && mixed.fields.h.components==1);
assert(size(D_coefficients,1)==4 && size(h_coefficients,1)==4);
assert(size(D_coefficients,2)==24 && size(h_coefficients,2)==3);
assert(D_coefficients(3,2)==1 && D_coefficients(3,11)==2 && D_coefficients(3,22)==3);
assert(D_coefficients(4,4)==4 && D_coefficients(4,13)==5 && D_coefficients(4,24)==6);
assert(norm(h_coefficients(3:4,:)-initial_h,"fro")==0);

matrix faces_128=linspace(0,1,129);
matrix large_D=ones(128,128)*C.e2;
record large=pdeflux(frozen_plane,faces_128,faces_128,options(D=large_D,h=zeros(128,128)),
    options(times=[0,.01],speed=0));
matrix large_coefficients=large.fields.D.coefficients;
assert(size(large_coefficients,1)==256 && size(large_coefficients,2)==1024);
assert(large_coefficients(256,1019)==1);
)PENTA";

void planarInvalidInputs(const runtime::ExecutionOptions& options) {
    const std::string edges = "[0,1,2,3],[0,2,4],";
    const std::string initial = "[1,2,3;4,5,6],";
    const std::string settings = "times=[0,.1],speed=1,parameters=options(velocity_x=1,velocity_y=0)";
    const std::string prefix = planarCallback + "record invalid=pdeflux(transport_plane,";
    reject(prefix + edges + "[1,2;3,4;5,6],options(" + settings + "));", options,
        "A planar initial matrix must have y rows and x columns.");
    reject(prefix + "[0,1,2,3],[0,2,3]," + initial + "options(" + settings + "));", options,
        "A nonuniform planar y grid is rejected.");
    reject(prefix + edges + initial + "options(max_work=1," + settings + "));", options,
        "The per-solve planar work budget is enforced.");
    reject(advection + "record invalid=pdeflux(transport," + edges + initial + "options(" + settings + "));",
        options, "A one-dimensional callback signature cannot be used for a planar solve.");
}

void invalidInputs(const runtime::ExecutionOptions& options) {
    const std::string settings = "options(times=[0,.1],speed=1,parameters=options(velocity=1))";
    const std::string grid = "[0,.25,.5,.75,1]";
    const std::string prefix = advection + "record invalid=pdeflux(transport,";
    reject(prefix + "[0,.2,.5,.75,1],[1,2,3,4]," + settings + ");", options,
        "A nonuniform grid is rejected.");
    reject(prefix + grid + ",[1,2,3]," + settings + ");", options,
        "There must be one cell average per cell.");
    const std::string call = prefix + grid + ",[1,2,3,4],options(parameters=options(velocity=1),";
    reject(call + "times=[0,.1],speed=-1));", options, "A negative speed bound is rejected.");
    reject(call + "times=[0,.1],speed=1,cfl=.75,order=2));", options,
        "Second-order CFL above the supported maximum is rejected.");
    reject(call + "times=[0,.1,.1],speed=1));", options, "Duplicate requested times are rejected.");
    reject(call + "times=[0,1],speed=1,max_steps=1));", options, "The step budget is enforced.");
    reject(advection + "record invalid=pdeflux(transport," + grid +
        ",[1,2,3,4],options(times=[0,.1],speed=1));", options, "Required fixed parameters are checked.");
    reject(R"PENTA(
function real interpreted_flux(real t,real s,real n,real u) {return n*u;}
record invalid=pdeflux(interpreted_flux,[0,.25,.5,.75,1],[1,2,3,4],options(times=[0,.1],speed=1));
)PENTA", options, "An ordinary interpreted callback is rejected.");
    reject(R"PENTA(
native function real wrong_normal(real t,real s,integer n,real u) {return n*u;}
record invalid=pdeflux(wrong_normal,[0,.25,.5,.75,1],[1,2,3,4],options(times=[0,.1],speed=1));
)PENTA", options, "The callback must receive a real oriented normal.");
    const std::string algebras = R"PENTA(
algebra C=builtin_algebra("clifford",options(p=3,q=0));
algebra K=builtin_algebra("clifford",options(p=2,q=1));
matrix<C,1,4> c=[C.e1,C.e2,C.e3,C.e12];
matrix<K,1,4> k=[K.e1,K.e2,K.e3,K.e12];
native function element<C> right_type(real t,real s,real n,element<C> q) {return n*q;}
native function element<K> wrong_return(real t,real s,real n,element<C> q) {return n*K.e1;}
)PENTA";
    reject(algebras + "record invalid=pdeflux(wrong_return," + grid +
        ",c,options(times=[0,.1],speed=1));", options,
        "A flux cannot substitute a different algebra of the same dimension.");
    reject(algebras + "record invalid=pdeflux(right_type," + grid +
        ",k,options(times=[0,.1],speed=1));", options,
        "An initial array cannot substitute a different algebra of the same dimension.");
}

void cancellation(runtime::ExecutionOptions options) {
    const std::string prefix = advection + R"PENTA(
matrix faces=linspace(0,1,1025);
matrix initial=ones(1,1024);
record stopped=pdeflux(transport,faces,initial,options(speed=1,cfl=.4,order=2,
    parameters=options(velocity=1),times=)PENTA";
    run(prefix + "[0,.006]));", options, "Warm the native callback before a cancellation test.");
    options.cancellation = std::make_shared<std::atomic_bool>(false);
    const auto flag = options.cancellation;
    runtime::InterpreterSession session;
    const auto seed = session.submit("real retained=17;", {}, options);
    expect(seed.ok(), "Seed the command workspace before the interrupted run.");
    const auto start = Clock::now();
    std::jthread interrupt([flag] {
        std::this_thread::sleep_for(25ms);
        flag->store(true);
    });
    const auto result = session.runFile(prefix + "[0,3]));", {}, options);
    interrupt.join();
    const bool cancelled = result.status == runtime::ExecutionStatus::Cancelled;
    expect(cancelled, "An interrupted long native flux solve reports Cancelled.");
    if (!cancelled) diagnostics(result);
    expect(Clock::now() - start < 5s, "Native flux cancellation is prompt.");
    flag->store(false);
    const auto reused = session.submit("assert(retained==17);", {}, options);
    expect(reused.ok(), "Cancellation restores the earlier Command Window workspace.");
    if (!reused.ok()) diagnostics(reused);
}
}

int main() {
    const auto directory = std::filesystem::temp_directory_path() /
        ("penta-flux-language-" + std::to_string(Clock::now().time_since_epoch().count()));
    try {
        std::filesystem::create_directories(directory);
        runtime::ExecutionOptions options;
        options.dataDirectory = directory;
        options.odeCacheDirectory = directory / "cache/odes";
        run(advection + scalarChecks, options, "Periodic scalar advection, convergence, conservation and stationary flux.");
        run(orderedChecks, options, "Both ordered Clifford fluxes and mixed-algebra field layouts match their references.");
        run(nonlinearChecks, options, "The nonlinear scalar flux follows the smooth characteristic solution.");
        run(advection + planarCallback + planarChecks, options,
            "Planar transport agrees with one-dimensional slices and preserves ordered mixed Clifford fields.");
        planarInvalidInputs(options);
        invalidInputs(options);
        cancellation(options);
    } catch (const std::exception& error) {
        ++failures;
        std::cerr << "Unexpected exception: " << error.what() << '\n';
    }
    std::error_code ignored;
    std::filesystem::remove_all(directory, ignored);
    std::cout << checks << " public PDE flux checks, " << failures << " failures\n";
    return failures == 0 ? 0 : 1;
}
