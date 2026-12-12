% Solve x'(t)=0.75*x(t)-0.75*x(t-1)+0.25*x'(t-1).
use_algebra("A_gamma", gamma=1);
record motion = ddesolve_neutral(0.75, -0.75, 0.25, [0; 0.5; 1], [1; 1; 1],
    options(delay=1, steps_per_delay=8, steps=24));
% The compatible affine history extends as x(t)=1+t.
assert(abs(motion.t(end)-3)<1e-12);
assert(abs(motion.values(end)-4)<1e-12);
assert(abs(motion.derivatives(end)-1)<1e-12);
assert(abs(motion.initial_derivative_jump(1))<1e-12);
display("Neutral solution and derivative at t=3:", motion.values(end), motion.derivatives(end));
