% The rate is a fixed typed parameter. The original lower terminal is t=2.
ode relaxation_model(t, real y; real rate) {
    y'=-rate*y;
}
record first=fdesolve(relaxation_model,1,options(alpha="1/2",t0=2,t1=2.5,
    steps=64,method="pi_trapezoid",parameters=options(rate=1.25),
    output_stride=4,checkpoint=1));
assert(first.completed==1 && first.checkpoint_available==1);
record retained=analysisrecord("Binary64 Caputo continuation",options(history=first.checkpoint));
saveanalysis("binary64-caputo-history.penta-analysis",retained);
record restored=loadanalysis("binary64-caputo-history.penta-analysis",retained);
record continued=fderesume(relaxation_model,restored.data.history,
    options(additional_steps=64));
record uninterrupted=fdesolve(relaxation_model,1,options(alpha="1/2",t0=2,t1=3,
    steps=128,method="pi_trapezoid",parameters=options(rate=1.25)));
assert(continued.completed==1 && uninterrupted.completed==1);
assert(continued.lower_terminal==2 && continued.t(1,1)==2.5);
assert(continued.h==first.h && continued.jacobian=="native_automatic");
assert(abs(continued.values(end,1)-uninterrupted.values(end,1))<1e-12);
display("Method, lower terminal, final time and evidence");
display(continued.actual_method,continued.lower_terminal,continued.last_time,continued.evidence);
display("Terminal difference from an uninterrupted integration");
display(continued.values(end,1)-uninterrupted.values(end,1));
figure(1);
plot(uninterrupted.t,uninterrupted.values);
title("Implicit Caputo relaxation with retained history");
xlabel("Time");
ylabel("State");
