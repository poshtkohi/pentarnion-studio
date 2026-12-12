native function real candidate_transition(real time,real x,real u,real rate) {
    return rate*x + u*rate^2;
}
native function real candidate_observation(real time,real x,real u,real rate) {
    return x^2 + rate*time;
}
record design_baseline=options(initial=1,grid=[0;1],inputs=0,schedule=[2,1],noise=1);
record design_initial=options(initial=2,grid=[0;1],inputs=0,schedule=[2,1],noise=1);
record design_protocol=options(initial=1,grid=[0;1],inputs=1,schedule=[2,1;1,1],noise=[1,0.5;0.5,1]);
record discrete_design=bayes_trajectory_design(@candidate_transition,@candidate_observation,2,1,
    (design_baseline,design_initial,design_protocol));
assert(discrete_design.best_index==3);
assert(abs(discrete_design.best_sensitivity(1,1)-61)<1e-12);
assert(abs(discrete_design.best_sensitivity(2,1))<1e-12);
assert(discrete_design.best_schedule(1,1)==2 && discrete_design.best_schedule(2,1)==1);
assert(abs(discrete_design.information_gain(1,1)-0.5*log(26))<1e-12);
assert(abs(discrete_design.information_gain(3,1)-0.5*log(1+61^2/0.75))<1e-12);

native function real driven_rate(real time,real x,real u,real rate) {
    return rate*u;
}
native function real read_state(real time,real x,real u,real rate) {
    return x;
}
record design_cancel=options(initial=2,grid=[0;0.5;2],inputs=[3;-1],schedule=[3,1],noise=1);
record design_gain=options(initial=2,grid=[0;0.5;2],inputs=[1;2],schedule=[3,1],noise=1);
record continuous_design=bayes_trajectory_design(@driven_rate,@read_state,2,1,
    (design_cancel,design_gain),options(method="rk4"));
assert(continuous_design.best_index==2);
assert(abs(continuous_design.best_mean(1,1)-9)<1e-12);
assert(abs(continuous_design.best_sensitivity(1,1)-3.5)<1e-12);
display("Discrete experiment scores",discrete_design.information_gain);
display("Continuous experiment scores",continuous_design.information_gain);

% Unsorted schedules can select different channels of a multistate model.
native function [real next_x,real next_y] transition_pair(real time,real x,real y,real u,real v,real r1,real r2) {
    return r1*x+u,r2*y+v;
}
native function [real total,real contrast] observation_pair(real time,real x,real y,real u,real v,real r1,real r2) {
    return x+y,x-y+r2;
}
record sample_pair_initial=options(initial=[2;3],grid=[0;1],inputs=[1,4],schedule=[1,1;1,2],noise=[1,0;0,1]);
record sample_pair_final=options(initial=[2;3],grid=[0;1],inputs=[1,4],schedule=[2,2;2,1],noise=[1,0;0,1]);
record pair_design=bayes_trajectory_design(@transition_pair,@observation_pair,[2;3],[1,0;0,1],
    (sample_pair_initial,sample_pair_final));
assert(pair_design.best_index==2);
assert(pair_design.best_mean(1,1)==-5 && pair_design.best_mean(2,1)==18);
assert(pair_design.best_sensitivity(1,1)==2 && pair_design.best_sensitivity(1,2)==-2);
assert(pair_design.best_sensitivity(2,1)==2 && pair_design.best_sensitivity(2,2)==3);
assert(abs(pair_design.information_gain(2,1)-0.5*log(122))<1e-12);
