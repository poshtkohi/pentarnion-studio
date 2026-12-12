syms x y z w u v real;
symbolic_matrix states=[x;y;z;w;u;v];
symbolic_matrix field=[x*(1-x^2-y^2)/8-y+w/64;
    y*(1-x^2-y^2)/8+x; x^2-y^2-4*x*y-z;
    -w/2+u/16; -u/3+v/16; -v/4];
symbolic_matrix low=symexactmatrix("[-9/8;-9/8;-9/8;-9/8;-9/8;-9/8]");
symbolic_matrix high=symexactmatrix("[9/8;9/8;9/8;9/8;9/8;9/8]");
record found=sympoly("scan_spatial_orbits",field,states,options(
    lower=low,upper=high,period=symexactmatrix("[627/100;63/10]"),
    region_depth=1,section_boxes=1,section_depth=0,probe_budget=1,
    pieces=12,least_period_pieces=48));
assert(found.state_count==6 && found.probes_certified==1);
assert(found.contained_returns==1 && found.least_period_verified_count==1);
assert(found.coverage_complete==0);
display("Certified contained orbit and least-period count",found.contained_returns,found.least_period_verified_count);

% A box containing an equilibrium needs a weak-drift argument to exclude cycles.
symbolic_matrix damped=[y;-x-x^3-y;-(1+x^2)*z;-w;-u;-v];
symbolic energy=x^2/2+x^4/4+y^2/2+z^2/2+w^2/2+u^2/2+v^2/2;
record absent=sympoly("scan_spatial_orbits",damped,states,options(
    lower=low,upper=high,period=symexactmatrix("[1/10;10]"),lyapunov=energy,region_depth=0));
assert(absent.lyapunov_exclusion_proved==1 && absent.orbit_excluded==1);
assert(absent.coverage_complete==1 && absent.steps_attempted==0);
display(absent.outcome);
