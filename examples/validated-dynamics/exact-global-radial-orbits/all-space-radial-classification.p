% Enumerate every periodic orbit of a four-state radial polynomial field.
syms x y z w real;
symbolic s=x^2+y^2;
symbolic h=s*(s-1)^2*(s-4)*(s+1);
symbolic_matrix field=[x*h+2*y;y*h-2*x;-z+x^2-y^2+8*x*y;w+z-3*x+y-x^2+y^2];
record classified=sympoly("classify_radial_orbits",field,[x;y;z;w]);
assert(classified.coverage_complete==1 && classified.orbit_count==2);
assert(classified.least_period_verified==1 && classified.period_over_pi=="1");
assert(symzero(classified.value(1)-(x^2-y^2))=="proved");
assert(symzero(classified.value(2)-(x+y))=="proved");
assert(symzero(classified.radius_squared_intervals(1,3)-2)=="proved");
display(classified.text);
mathdisplay(classified.radius_squared_intervals);
mathdisplay(classified.value);

% All positive radii yield distinct nonplanar orbits of least period 2*pi.
record family=sympoly("classify_radial_orbits",[-y;x;-z+x^2-y^2-4*x*y],[x;y;z]);
assert(family.coverage_complete==1 && family.continuum==1 && family.orbit_count==-1);
assert(family.period_over_pi=="2" && symzero(family.value(1)-(x^2-y^2))=="proved");
display(family.text);

% Radial drift is positive away from the origin in this example.
record empty_space=sympoly("classify_radial_orbits",[x*(s+1)-y;y*(s+1)+x;-z],[x;y;z]);
assert(empty_space.coverage_complete==1 && empty_space.orbit_excluded==1);
display(empty_space.text);
