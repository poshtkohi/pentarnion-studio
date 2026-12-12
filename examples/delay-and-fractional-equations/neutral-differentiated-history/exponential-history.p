% x(t)=exp(t) is an exact solution when both the delayed state and slope match.
native function real history_exp(real t) {
    return exp(t);
}
native function real exponential_neutral(real t, real x, real past, real past_rate) {
    real difference=past_rate-past;
    return x+.25*difference/(1+difference*difference);
}
record model=ddesolve_neutral_native(@exponential_neutral,.5,@history_exp,"automatic",
    options(duration=1.5,step=.015625,history_samples=33));
assert(model.history_rows==33 && model.history_source=="compiled_with_automatic_derivative");
assert(abs(model.values(end)-exp(1.5))<1e-7);
assert(abs(model.derivatives(end)-exp(1.5))<5e-7);
assert(abs(model.initial_derivative_jump(1))<1e-14);
assert(abs(model.sampled_neutral_gain-.25)<1e-12);
display("Computed state at t=1.5 ",model.values(end));