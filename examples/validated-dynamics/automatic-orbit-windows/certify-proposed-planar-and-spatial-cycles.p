% The attracting planar cycle has no supplied region or period window.
syms x y z real;
symbolic_matrix planar=[x*(1-x^2-y^2)/8-y;y*(1-x^2-y^2)/8+x];
record cycle=sympoly("scan_spatial_orbits",planar,[x;y],
    options(seed=symexact([1;0]),horizon=8,pilot_steps=512,region_depth=0,
    section_boxes=1,pieces=12,least_period_pieces=48,probe_radius=rational("1/1000000"),probe_rk_pieces=768,probe_budget=1));
assert(cycle.automatic_region_proposed==1 && cycle.contained_returns==1);
assert(cycle.least_period_verified_count==1 && cycle.coverage_complete==0);
display(cycle.text);

% A transverse attracting coordinate gives a spatial periodic trajectory.
record spatial=sympoly("scan_spatial_orbits",
    [x*(1-x^2-y^2)/8-y;y*(1-x^2-y^2)/8+x;-z],[x;y;z],
    options(seed=symexact([1;0;0]),horizon=8,pilot_steps=512,region_depth=0,
    section_boxes=1,pieces=12,least_period_pieces=48,probe_radius=rational("1/1000000"),probe_rk_pieces=768,probe_budget=1));
assert(spatial.automatic_region_proposed==1 && spatial.contained_returns==1);
display(spatial.text);
