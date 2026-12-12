% Validate an ambient 3D cycle, not a planar projection alone.
syms x y z real;
symbolic orbit_graph=x^2-y^2;
symbolic graph_error=z-orbit_graph;
symbolic radial_flow=1-x^2-y^2;
symbolic turn_rate=2+x/3;
symbolic ambient_x=radial_flow*x-turn_rate*y+graph_error/8;
symbolic ambient_y=radial_flow*y+turn_rate*x-graph_error/8;
symbolic ambient_z=2*x*ambient_x-2*y*ambient_y-3*graph_error;
record cycle=sympoly("certify_periodic_curve",[ambient_x;ambient_y;ambient_z],[x;y;z],
    options(graph=orbit_graph));
assert(cycle.orbit_exists==1 && cycle.invariance_verified==1 && cycle.nonplanar_proved==1);
assert(cycle.ambient_dimension==3 && cycle.stability=="hyperbolic_attractor");
real analytic_period=6*acos(-1)/sqrt(35);
assert(cycle.has_binary64_period==1 && cycle.period_lower<=analytic_period && cycle.period_upper>=analytic_period);
display(cycle.text);
display([cycle.period_lower,cycle.period_upper]);

% Preserving a circular projection does not ensure ambient invariance.
record comparison=sympoly("certify_periodic_curve",[-y;x;z-z],[x;y;z],options(graph=orbit_graph));
assert(comparison.orbit_exists==0 && comparison.outcome=="invariance_disproved");
display(comparison.text);

% A shifted 4D curve uses one graph component for each additional state.
syms w real;
symbolic normalized_c=(x-1)/2;
symbolic normalized_s=(y+2)/2;
symbolic lifted_z=normalized_c^2-normalized_s^2-(z-normalized_c*normalized_s);
symbolic lifted_w=-3*normalized_c^2*normalized_s-(w-normalized_c^3);
record shifted=sympoly("certify_periodic_curve",[-(y+2);x-1;lifted_z;lifted_w],[x;y;z;w],
    options(graph=[x*y;x^3],center=symexact([1;-2]),radius="2",prove_stability=0));
assert(shifted.orbit_exists==1 && shifted.ambient_dimension==4 && shifted.nonplanar_proved==1);
real circle_period=2*acos(-1);
assert(shifted.has_binary64_period==1 && shifted.period_lower<=circle_period && shifted.period_upper>=circle_period);
display([shifted.period_lower,shifted.period_upper]);
