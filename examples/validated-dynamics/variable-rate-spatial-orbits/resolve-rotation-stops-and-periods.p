% Two rotating circles and one stationary circle share a radial drift.
syms x y z real;
symbolic radius_sq=x^2+y^2;
symbolic drift=(radius_sq-1)*(radius_sq-4)*(radius_sq-9);
symbolic omega=radius_sq-4;

record family=sympoly("classify_radial_orbits",
    [x*drift-omega*y;y*drift+omega*x;-z+x],[x;y;z]);
assert(family.coverage_complete==1 && family.orbit_count==2);
assert(family.least_period_verified==1 && family.orbit_embedding_materialized==1);
assert(family.period_over_pi=="");
assert(symnumeric(family.stationary_radius_squared_intervals(1,1))<4);
assert(symnumeric(family.stationary_radius_squared_intervals(1,2))>4);

% Each row encloses its own least period divided by pi.
assert(abs(symnumeric(family.period_over_pi_intervals(1,1))-2/3)<0.00001);
assert(abs(symnumeric(family.period_over_pi_intervals(2,2))-2/5)<0.00001);
symbolic lift_on_circle=symsubs(symsubs(family.orbit_embedding(3),x,1),y,0);
assert(symzero(lift_on_circle-1/10)=="proved");
mathdisplay(family.period_over_pi_intervals);
mathdisplay(family.orbit_embedding);

% The lift rate can depend on squared radius independently of the angular rate.
record punctured=sympoly("classify_radial_orbits",
    [-(radius_sq-1)*y;(radius_sq-1)*x;-(radius_sq+1)*z+x],[x;y;z]);
assert(punctured.coverage_complete==1 && punctured.continuum==1);
assert(punctured.least_period_verified==1 && punctured.orbit_embedding_materialized==1);
assert(symnumeric(punctured.stationary_radius_squared_intervals(1,1))<1);
assert(symnumeric(punctured.stationary_radius_squared_intervals(1,2))>1);
