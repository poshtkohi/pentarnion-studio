syms x y z real;
symbolic_matrix field=[x*(1-x^2-y^2)/8-y;
    y*(1-x^2-y^2)/8+x;
    x^2-y^2-4*x*y-z];

% The phase, section location, state and period center are all generated from this wide region.
symbolic_matrix low=symexactmatrix("[-9/8;-9/8;-9/8]");
symbolic_matrix high=symexactmatrix("[9/8;9/8;9/8]");
record result=sympoly("scan_spatial_orbits",field,[x;y;z],options(
    lower=low,upper=high,period=symexactmatrix("[627/100;63/10]"),
    region_depth=1,section_boxes=1,section_depth=0,probe_budget=1,
    probe_radius=rational("1/50000000"),pieces=12,least_period_pieces=48));
assert(result.probes_certified==1 && result.contained_returns==1);
assert(result.least_period_verified_count==1);
assert(result.coverage_complete==0 && result.orbit_excluded==0);
display("Certified contained return and least period",result.contained_returns,result.least_period_verified_count);
display("Global coverage complete",result.coverage_complete);
