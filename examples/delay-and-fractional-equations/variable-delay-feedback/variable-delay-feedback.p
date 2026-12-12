% Integrate a retarded equation with a decreasing, time-dependent delay.
use_algebra("A_gamma", gamma=1);
native function real delayed_feedback(real t, real current, real delayed) {
    return delayed;
}
% The specified history is a triangle on [-1, 0]. The retarded argument
% runs from -1 to 0 over [0, 0.75], so its integral is exactly 0.75.
record varying = ddesolve_variable(@delayed_feedback, [0; 2; 0],
    options(delay_schedule=[0, 1; 0.75, 0.75], step=0.19));
assert(abs(varying.t(end)-0.75)<1e-12);
assert(abs(varying.values(end)-0.75)<1e-12);
assert(abs(varying.potential_breakpoints(2)-0.375)<1e-12);
display("Variable-delay final state:", varying.values(end));
display("Propagated breakpoints:", varying.potential_breakpoints);
