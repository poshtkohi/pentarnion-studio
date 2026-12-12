% Half-order relaxation with a weakly singular ordinary derivative at t=0.
native function real relaxation(real t,real y) {
    return -y;
}
record run=fdesolve(@relaxation,1,options(alpha=0.5,t0=0,t1=2,steps=256,
    method="pece",refine=1));
assert(run.completed==1 && run.refinement_completed==1);
assert(run.rhs_values(1,1)==-1);
% The requested endpoint can differ from the computed last grid node by one ulp.
record endpoint=fdesolve(@relaxation,1,options(alpha=0.5,t1=1,steps=49,output_times=[1]));
assert(endpoint.completed && size(endpoint.t,1)==1 && endpoint.t(1,1)==1);
% Independent reference at t=1: e*erfc(1).
assert(abs(run.values(129,1)-0.4275835761558070)<0.001);
display("Caputo order, lower terminal, method, arithmetic and evidence");
display(run.alpha_source,run.lower_terminal,run.actual_method,run.backend,run.evidence);
display("Nested grid sizes and maximum absolute discrepancy at common nodes");
display(run.refinement_grids,run.refinement_discrepancies);
matrix reference=exp(run.t).*erfc(sqrt(run.t));
figure(1);
plot(run.t,run.values);hold("on");plot(run.t,reference);hold("off");
title("Half-order scalar relaxation");
xlabel("Time");
ylabel("State");
