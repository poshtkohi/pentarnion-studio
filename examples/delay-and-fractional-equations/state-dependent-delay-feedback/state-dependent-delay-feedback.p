% Manufacture x(t)=1+(t-t0) so the true delayed term is known.
use_algebra("A_gamma", gamma=1);
native function real state_feedback_lag(real t, real current, real base_lag) {
    return base_lag+current/(4*(1+current*current));
}
native function real affine_delay_feedback(real t, real current, real delayed, real base_lag) {
    return 1+delayed-current+base_lag+current/(4*(1+current*current));
}
record computed_delay=ddesolve_state(@affine_delay_feedback,@state_feedback_lag,[.125;1],
    options(t0=3,duration=1.5,step=.125,min_delay=.625,max_delay=.875,
        parameters=options(base_lag=.75),delay_parameters=options(base_lag=.75)));
assert(abs(computed_delay.t(end)-4.5)<1e-13);
assert(abs(computed_delay.values(end)-2.5)<1e-12);
assert(abs(computed_delay.lags(1)-.875)<1e-13);
assert(abs(computed_delay.lags(end)-(.75+2.5/(4*(1+2.5*2.5))))<1e-12);
assert(computed_delay.lag_evaluations==1+4*computed_delay.steps);
native function real affine_history(real t, real origin) {
    return 1+(t-origin);
}
record callback_delay=ddesolve_state(@affine_delay_feedback,@state_feedback_lag,@affine_history,
    options(t0=3,duration=1.5,step=.125,min_delay=.625,max_delay=.875,
        history_samples=3,history_parameters=options(origin=3),
        parameters=options(base_lag=.75),delay_parameters=options(base_lag=.75)));
assert(callback_delay.history_source=="compiled_function");
assert(abs(callback_delay.values(end)-computed_delay.values(end))<1e-12);
display("Final state:", callback_delay.values(end));
display("Initial and final lags:", [callback_delay.lags(1),callback_delay.lags(end)]);
