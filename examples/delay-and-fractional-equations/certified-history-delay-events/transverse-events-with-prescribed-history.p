syms x z t real;
% The unknown trajectory solves x'=-history(t-lag(t,x)).
record delayed_ode=sympoly("certified_history_delay_events",-z,x,options(
    time=t,delayed=z,history=1+t,lag=4/5+x/10,history_lower=-2,
    upper=rational("1/5"),sources=rational("-4/5")));
assert(delayed_ode.coverage_complete==1 && delayed_ode.event_count==1);
assert(symzero(delayed_ode.value(1,4)-1)=="proved");
mathdisplay(delayed_ode.value);

% Two crossings hidden by equal signs at the endpoints of [0,0.4].
% The solver encloses x(t) using the RHS and history, then checks each segment.
record hidden=sympoly("certified_history_delay_events",x,x,options(
    time=t,delayed=z,history=1,lag=t+1+(x-6/5)^2-1/400,
    history_lower=-2,upper=rational("2/5"),sources=-1,max_depth=12,max_steps=1024));
assert(hidden.coverage_complete==1 && hidden.event_count==2);
assert(symzero(hidden.value(1,4)-1)=="proved" && symzero(hidden.value(2,4)+1)=="proved");
mathdisplay(hidden.value);
