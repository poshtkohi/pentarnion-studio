% A nonlinear scalar delay benchmark and an ordered Pentarnion comparison.
use_algebra("A_gamma",gamma=1);
native function real delayed_square(real t,real present,real past,real gain) {
    return gain*past^2;
}
native function real initial_history(real t,real level) {
    return level;
}

% x'(t)=x(t-1)^2, x(t)=1 for -1 <= t <= 0.
% Then x(t)=1+t on [0,1] and x(2)=2+integral_1^2(t^2 dt)=13/3.
record samples=ddesolve(@delayed_square,[1;1],
    options(delay=1,steps=32,steps_per_delay=16,parameters=options(gain=1)));
record sampled_function=ddesolve(@delayed_square,@initial_history,
    options(delay=1,steps=32,steps_per_delay=16,history_samples=3,
            parameters=options(gain=1),history_parameters=options(level=1)));
assert(abs(samples.values(end,1)-13/3)<1e-12);
assert(sampled_function.rhs_evaluations==129);
assert(sampled_function.history_source=="compiled_function");
assert(samples.cache_key==sampled_function.cache_key);
assert(norm(samples.values-sampled_function.values,"fro")<1e-12);
display("x(2) = ",samples.values(end,1));

% The delayed product is evaluated with its source parentheses intact.
native function pentarnion left_feedback(real t,pentarnion present,pentarnion past) {
    return 0.1*((i*past)*ell)-0.2*present;
}
native function pentarnion right_feedback(real t,pentarnion present,pentarnion past) {
    return 0.1*(i*(past*ell))-0.2*present;
}
matrix history_rows=[0,0,1,0,0;0,0,1,0,0];
record left_flow=ddesolve(@left_feedback,history_rows,options(delay=1,steps=24,steps_per_delay=16));
record right_flow=ddesolve(@right_feedback,history_rows,options(delay=1,steps=24,steps_per_delay=16));
assert(left_flow.dimension==5 && left_flow.algebra_id=="A_gamma_v1");
assert(abs(left_flow.derivatives(1,1)+0.1/sqrt(2))<1e-12);
assert(abs(right_flow.derivatives(1,1)-0.1/sqrt(2))<1e-12);
assert(abs(left_flow.values(end,1)-right_flow.values(end,1))>0.1);
display("Final scalar coordinates for left and right brackets: ",left_flow.values(end,1),right_flow.values(end,1));
