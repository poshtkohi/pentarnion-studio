% A polynomial oscillator with a nonuniform angular velocity.
% The exact model has a stable cycle at radius 1 and period 6*pi/sqrt(35).
syms x y real;
symbolic radial=1-x^2-y^2;
symbolic rate=2+x/3;
symbolic_matrix field=[x*radial-rate*y;y*radial+rate*x];
record orbit=sympoly("certify_periodic_orbit",field,[x;y],
    options(inner_radius="9/10",outer_radius="11/10"));
assert(orbit.orbit_exists==1 && orbit.unique_in_annulus==1);
assert(orbit.stability=="hyperbolic_attractor" && orbit.direction=="ccw");
assert(orbit.has_binary64_period==1);
real analytic_period=6*acos(-1)/sqrt(35);
assert(orbit.period_lower<=analytic_period && orbit.period_upper>=analytic_period);
display(orbit.text);
display([orbit.period_lower,orbit.period_upper]);

% Time reversal gives a clockwise repelling cycle of the same period.
record unstable=sympoly("certify_periodic_orbit",-field,[x;y],
    options(inner_radius="9/10",outer_radius="11/10",time_direction="backward"));
assert(unstable.orbit_exists==1 && unstable.unique_in_annulus==1);
assert(unstable.stability=="hyperbolic_repeller" && unstable.direction=="cw");
display(unstable.text);

% Pure rotation has no strict radial signs so this check is inconclusive.
record center_report=sympoly("certify_periodic_orbit",[-y;x],[x;y],
    options(inner_radius="9/10",outer_radius="11/10"));
assert(center_report.orbit_exists==0 && center_report.outcome=="boundary_unresolved");
