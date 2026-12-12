% The radial oscillator has an attracting local Poincare map at y=0.
syms x y real;
symbolic_matrix field=[x*(1-x^2-y^2)/8-y;y*(1-x^2-y^2)/8+x];
record cycle=sympoly("scan_spatial_orbits",field,[x;y],
    options(seed=symexact([1;0]),horizon=8,pilot_steps=512,region_depth=0,
    section_boxes=1,pieces=12,least_period_pieces=48,probe_radius=rational("1/1000000"),
    probe_rk_pieces=768,probe_budget=1,return_linearization=1));
assert(cycle.contained_returns==1 && cycle.least_period_verified_count==1);
assert(cycle.return_map_verified_count==1);
display(cycle.text);

% The section x=1 is tangent to the same cycle, so no derivative is claimed.
record tangent=sympoly("discover_spatial_orbit",field,[x;y],
    options(section=symexact([1;0]),offset=1,lower=symexactmatrix("[-1/10000;62831/10000]"),
    upper=symexactmatrix("[1/10000;62833/10000]"),return_linearization=1));
assert(tangent.return_map_verified==0 && tangent.return_map_status=="unresolved");
assert(tangent.outcome=="section_transversality_unproved");
