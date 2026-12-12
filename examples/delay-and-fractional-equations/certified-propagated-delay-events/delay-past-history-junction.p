syms x z t real;
% The delayed value eventually refers to the numerically enclosed solution.
% The exact solution for t from 1/2 to 1 is 1+t+(t-1/2)^2/2.
symbolic_matrix source_times=symexactmatrix("[-1/4;1/4]");
record constant_lag=sympoly("certified_history_delay_events",z,x,options(
    time=t,delayed=z,history=1,lag=rational("1/2"),history_lower=-1,upper=1,
    sources=source_times,pieces=32,propagate=1));
assert(constant_lag.trajectory_complete==1 && constant_lag.coverage_complete==1);
assert(constant_lag.post_zero_slabs>0 && constant_lag.event_count==2);
assert(evalf(constant_lag.value(2,1))<0.75 && evalf(constant_lag.value(2,2))>0.75);
mathdisplay(constant_lag.value);

% Now q(t)=t-1/2-x(t)/20 depends on the unknown current state.
record state_lag=sympoly("certified_history_delay_events",z,x,options(
    time=t,delayed=z,history=1,lag=rational("1/2")+x/20,history_lower=-1,upper=1,
    sources=rational("1/10"),pieces=32,propagate=1));
assert(state_lag.coverage_complete==1 && state_lag.event_count==1 && state_lag.post_zero_slabs>0);
assert(evalf(state_lag.value(1,1))>0.65 && evalf(state_lag.value(1,2))<0.75);
mathdisplay(state_lag.value);

% Both delayed values participate in the RHS. Each lag has its own event track.
syms w real;
symbolic_matrix two_lags=symexactmatrix("[1/2;3/4]");
record double_lag=sympoly("certified_history_delay_events",z+w,x,options(
    time=t,delayed=[z;w],history=1,lag=two_lags,history_lower=-1,upper=1,
    sources=rational("1/8"),pieces=32,propagate=1));
assert(double_lag.coverage_complete==1 && double_lag.lag_count==2 && double_lag.event_count==2);
assert(evalf(double_lag.value(1,1))<0.625 && evalf(double_lag.value(1,2))>0.625);
assert(evalf(double_lag.value(2,1))<0.875 && evalf(double_lag.value(2,2))>0.875);
assert(evalf(double_lag.value(1,5))==1 && evalf(double_lag.value(2,5))==2);
mathdisplay(double_lag.value);