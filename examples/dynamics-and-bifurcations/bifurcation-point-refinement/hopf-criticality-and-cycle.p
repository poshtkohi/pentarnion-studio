% Isolated Hopf crossing, first Lyapunov coefficient and a periodic orbit seed.
clc; clear;
ode radial_hopf(t, real x, real y; real mu) {
    x' = mu*x - y - (x*x+y*y)*x;
    y' = x + mu*y - (x*x+y*y)*y;
}
record point = refinebifurcation(radial_hopf,[0,0],options(kind="hopf",
    parameters=options(mu=.01),parameter="mu",tolerance=1e-8,hopf_seed_step=.01));
record normal_form = point.hopf_normal_form;
assert(normal_form.criticality=="supercritical");
assert(abs(normal_form.first_lyapunov_coefficient+2)<1e-7);
assert(normal_form.orbit_parameter_direction==1);
display("Hopf parameter and angular frequency:",point.parameter,point.frequency);
display("First Lyapunov coefficient and criticality:",normal_form.first_lyapunov_coefficient,normal_form.criticality);
display("Shooting status, period and closure:",normal_form.orbit.status,normal_form.orbit.period,normal_form.orbit.closure_residual);
display("Floquet multipliers, real parts:",normal_form.orbit.multipliers_real);
assert(abs(normal_form.orbit.period-6.283185307179586)<1e-5);
assert(normal_form.orbit.closure_residual<1e-7);
