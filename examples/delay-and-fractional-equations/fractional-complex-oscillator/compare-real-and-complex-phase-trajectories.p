% One half-order linear oscillator in two equivalent coordinate descriptions.
ode real_oscillator(t,real x,real y) {
    x'=-0.5*x-y;
    y'=x-0.5*y;
}
native function complex complex_oscillator(real t, complex z, complex rate) {
    return rate*z;
}
complex z0=complex(1,0);
complex lambda=complex(-0.5,1);
record real_run=fdesolve(real_oscillator,[1;0],options(alpha="1/2",t0=0,t1=2,
    steps=128,method="pi_trapezoid",refine=1));
record complex_run=fdesolve(@complex_oscillator,z0,options(alpha="1/2",t0=0,t1=2,
    steps=128,method="pi_trapezoid",parameters=options(rate=lambda)));
assert(real_run.completed && complex_run.completed && real_run.refinement_completed);
assert(norm(real_run.values-complex_run.values,"fro")<1e-11);
assert(norm(complex_run.rhs_values(1,:)-[-0.5,1])<1e-13);

display("Caputo order and lower terminal",complex_run.alpha,complex_run.lower_terminal);
display("Method, arithmetic and evidence",complex_run.actual_method,complex_run.backend,complex_run.evidence);
display("Sampled coordinate differences on refinement",real_run.refinement_discrepancies);
figure(1);
subplot(1,2,1);
plot(complex_run.t,complex_run.values(:,1));hold("on");
plot(complex_run.t,complex_run.values(:,2));hold("off");
title("Real and imaginary components");
xlabel("Time");
subplot(1,2,2);
plot(complex_run.values(:,1),complex_run.values(:,2));
title("Phase trajectory");
xlabel("Real part");ylabel("Imaginary part");
