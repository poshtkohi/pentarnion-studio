use_algebra("A_gamma", gamma=1);

% A manufactured nonlinear equation with two delayed derivatives.
native function real neutral_two(real t, real now, real past1, real past2, real rate1, real rate2) {
    real e=rate1-(1+(t-.5)/2);
    real f=rate2-(1+(t-.75)/2);
    % The nonlinear slope correction vanishes along the sampled quadratic.
    real y=past1-(1+(t-.5)+(t-.5)*(t-.5)/4);
    return 1+t/2+.2*e/(1+e*e)+.15*f/(1+f*f)+.05*y*y;
}
matrix htime=[-.75;-.5;-.25;0];
matrix hstate=1+htime+htime.^2/4;
matrix hderivative=1+htime/2;
record two=ddesolve_neutral_native(@neutral_two,[.5;.75],hstate,hderivative,
    options(duration=1.5,step=.125,align_events=1,event_scan_substeps=4,neutral_gain_limit=.5));
assert(two.lag_count==2 && two.event_count>0);
assert(abs(two.values(end)-3.0625)<1e-10);
assert(abs(two.derivatives(end)-1.75)<1e-10);
assert(abs(two.sampled_neutral_gain-.35)<1e-10);

% The same exact trajectory with a genuinely state-dependent lag.
native function real changing_lag(real t, real state) {
    return .75+.125*state/(1+state*state);
}
native function real neutral_variable(real t, real now, real past, real rate) {
    real model=1+t+t*t/4;
    real q=t-(.75+.125*model/(1+model*model));
    real e=rate-(1+q/2);
    return 1+t/2+.2*e/(1+e*e)+.05*(now-model)*(past-(1+q+q*q/4));
}
matrix vtime=[-.8125;-.609375;-.40625;-.203125;0];
matrix vstate=1+vtime+vtime.^2/4;
matrix vderivative=1+vtime/2;
record changing=ddesolve_neutral_native(@neutral_variable,@changing_lag,vstate,vderivative,
    options(duration=1.5,step=.125,min_delay=.6875,max_delay=.8125));
assert(abs(changing.values(end)-3.0625)<1e-7);
assert(abs(changing.derivatives(end)-1.75)<1e-7);
real last_state=changing.values(end);
assert(abs(changing.lags(end)-(.75+.125*last_state/(1+last_state^2)))<1e-12);
display("Observed maximum delayed-derivative gains ",two.sampled_neutral_gain," ",changing.sampled_neutral_gain);

% Mix one fixed lag with the state-dependent lag, preserving argument order.
native function real neutral_mixed(real t, real now, real past1, real past2, real rate1, real rate2) {
    real model=1+t+t*t/4;
    real q=t-(.75+.125*model/(1+model*model));
    real deviation=rate2-(1+q/2);
    return 1+t/2+.125*(rate1-(1+(t-.5)/2))+.1*deviation/(1+deviation*deviation);
}

record mixed=ddesolve_neutral_native(@neutral_mixed,(.5,@changing_lag),vstate,vderivative,
    options(duration=1.5,step=.125,min_delay=[.5;.6875],max_delay=[.5;.8125],
        align_events=1,event_search="stationary",event_scan_substeps=4));
assert(mixed.lag_count==2 && mixed.event_count>0 && mixed.lag_evaluations>0);
assert(mixed.lags(end,1)==.5 && abs(mixed.lags(end,2)-changing.lags(end))<1e-7);
assert(abs(mixed.values(end)-3.0625)<1e-7);
assert(abs(mixed.sampled_neutral_gain-.225)<1e-10);

% A five-coordinate neutral equation. Preserve the grouping of the slope term.
native function pentarnion neutral_algebra(real t, pentarnion now, pentarnion past, pentarnion rate) {
    pentarnion target=1+i+j+ell;
    return target+.05*(rate-target)+.001*((rate*rate)*i-(target*target)*i);
}

native function pentarnion algebra_history(real t) {
    return 1+t*(1+i+j+ell);
}

record five=ddesolve_neutral_native(@neutral_algebra,.5,@algebra_history,"automatic",
    options(duration=1,step=.125,history_samples=5,neutral_gain_limit=.5));
assert(five.dimension==5 && five.history_rows==5);
assert(norm(five.values(end,:)-[2,1,1,0,1])<1e-12);
assert(norm(five.derivatives(end,:)-[1,1,1,0,1])<1e-12);
assert(five.sampled_neutral_gain>.05 && five.sampled_neutral_gain<.5);
