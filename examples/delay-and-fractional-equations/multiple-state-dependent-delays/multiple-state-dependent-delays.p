% A two-lag model with the exact affine solution x(t)=1+t-t0.
use_algebra("A_gamma",gamma=1);
native function real short_lag(real t,real current,real baseline) {
    return baseline+.125*current/(1+current*current);
}
native function real long_lag(real t,real current,real baseline) {
    return baseline-.125*current/(1+current*current);
}
native function real two_lag_feedback(real t,real current,real short_past,real long_past) {
    real displacement=.125*current/(1+current*current);
    return 1+2*(short_past-current+.625+displacement)
        +.5*(long_past-current+1.125-displacement);
}
record trajectory=ddesolve_state(@two_lag_feedback,(@short_lag,@long_lag),[-.25;1],
    options(t0=3,duration=2,step=.125,min_delay=[.5625,1],max_delay=[.6875,1.25],
        delay_parameters=(options(baseline=.625),options(baseline=1.125))));
assert(trajectory.lag_count==2);
assert(abs(trajectory.t(end)-5)<1e-14);
assert(abs(trajectory.values(end)-3)<1e-12);
assert(abs(trajectory.lags(1,1)-.6875)<1e-13);
assert(abs(trajectory.lags(1,2)-1.0625)<1e-13);
assert(abs(trajectory.lags(end,1)-.6625)<1e-13);
assert(abs(trajectory.lags(end,2)-1.0875)<1e-13);
assert(trajectory.lag_evaluations==2*trajectory.rhs_evaluations);
assert(trajectory.lag_lower_bounds(1)==.5625 && trajectory.lag_upper_bounds(2)==1.25);
display("Final state",trajectory.values(end));
display("Initial and final short and long lags", [trajectory.lags(1,1),trajectory.lags(1,2);
    trajectory.lags(end,1),trajectory.lags(end,2)]);
