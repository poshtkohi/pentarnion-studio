syms x y z real;
% Positive vertical drift rules out every periodic orbit contained in this 3D box.
record spatial=sympoly("exclude_periodic_orbits",[-y;x;x^2-4*x+4],[x;y;z],
    options(lower=symexactmatrix("[0;0;0]"),upper=symexactmatrix("[1;1;1]"),
        weight=symexactmatrix("[0;0;1]"),max_boxes=128));
assert(spatial.orbit_excluded==1 && spatial.sign==1 && spatial.boxes_attempted>1);

% Planar damping makes the divergence strictly negative on the whole box.
record damped=sympoly("exclude_periodic_orbits",[y;-x-y],[x;y],
    options(method="bendixson",lower=symexactmatrix("[-2;-2]"),upper=symexactmatrix("[2;2]")));
assert(damped.orbit_excluded==1 && damped.sign==-1);

% A center has closed orbits. A zero derivative admits no sign certificate.
record center=sympoly("exclude_periodic_orbits",[-y;x],[x;y],
    options(method="bendixson",lower=symexactmatrix("[-2;-2]"),
        upper=symexactmatrix("[2;2]"),max_boxes=2));
assert(center.orbit_excluded==0 && center.outcome=="box_budget_exhausted");
display(spatial.outcome);
display(damped.outcome);
display(center.outcome);