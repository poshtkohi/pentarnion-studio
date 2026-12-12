syms x y z real;
symbolic_matrix coordinates=[x;y;z];

% This entire real three-dimensional box contracts despite containing an equilibrium.
record empty_region=sympoly("scan_spatial_orbits",[-x;-2*y;-3*z],coordinates,options(
    lower=symexactmatrix("[-1;-1;-1]"),upper=symexactmatrix("[1;1;1]"),period=symexactmatrix("[1/10;10]")));
assert(empty_region.coverage_complete==1 && empty_region.orbit_excluded==1);
assert(empty_region.sections_generated==0);

% Narrow region around one phase of a nonplanar coupled orbit.
% Its cut planes and their exact section domains are generated automatically.
symbolic_matrix field=[x*(1-x^2-y^2)/8-y;
    y*(1-x^2-y^2)/8+x;
    x^2-y^2-4*x*y-z];
record nearby=sympoly("scan_spatial_orbits",field,coordinates,options(
    lower=symexactmatrix("[99999999/100000000;-1/1000000;99999999/100000000]"),
    upper=symexactmatrix("[100000002/100000000;1/1000000;100000002/100000000]"),
    period=symexactmatrix("[628318530/100000000;628318533/100000000]"),
    region_depth=2,initial_depth=2,section_boxes=1,pieces=12,least_period_pieces=48));
assert(nearby.sections_generated==3 && nearby.sections_complete==3 && nearby.root_count==3);
assert(nearby.least_period_verified_count==3 && nearby.same_orbit_pairs==3);
assert(nearby.outside_returns==3 && nearby.orbit_excluded==1);
display("Section returns and certified same-orbit pairs",nearby.root_count,nearby.same_orbit_pairs);
display("Contained nonconstant orbits excluded",nearby.orbit_excluded);
