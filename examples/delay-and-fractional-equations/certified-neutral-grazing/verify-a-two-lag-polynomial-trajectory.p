syms x t a b u v real;
symbolic q_a=-(t-1)^2;
symbolic q_b=t-1/2;
symbolic field=1+a-q_a-q_a^2+(v-1)*(b-q_b-(v-1)^2/4)+(u-1)*(a-q_a-(u-1)^2/4);
record events=sympoly("certified_polynomial_delay_events",field,x,options(
    time=t,delayed=[a;b],delayed_derivatives=[u;v],history=t+t^2,continuation=t,
    lag=[t+(x-1)^2;1/2+(x-t)^2],history_lower=-1,upper=2,sources=0));
assert(events.witness_verified==1 && events.neutral_witness==1);
assert(events.lag_count==2 && events.branch_pattern_count==2 && events.event_count==2);
assert(symzero(events.value(1,5)-1)=="proved");
assert(symzero(events.value(2,5)-2)=="proved");
mathdisplay(events.value);

record broken=sympoly("certified_polynomial_delay_events",field,x,options(
    time=t,delayed=[a;b],delayed_derivatives=[u;v],history=2*t+t^2,continuation=t,
    lag=[t+(x-1)^2;1/2+(x-t)^2],history_lower=-1,upper=2,sources=0));
assert(broken.witness_verified==0 && broken.verification=="history_derivative_junction_mismatch");
