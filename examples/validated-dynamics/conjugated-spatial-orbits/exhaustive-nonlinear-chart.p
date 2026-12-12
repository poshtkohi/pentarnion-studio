% Certify every periodic orbit after a global nonlinear change of coordinates.
syms x y z w real;
symbolic q=x+z^2;
symbolic radius_sq=q^2+y^2;
symbolic drift=(radius_sq-1)*(radius_sq-4);
symbolic dz=-z-2*w-4*q*y+q^2-y^2+2*q+2*y;
symbolic dw=2*z-w+2*q-2*q^2+2*y^2;
symbolic_matrix coordinates=[x;y;z;w];
symbolic_matrix field=[q*drift-y-2*z*dz;y*drift+q;dz;dw];
symbolic_matrix forward=[x+z^2;y;z;w];
symbolic_matrix back=[x-z^2;y;z;w];

record result=sympoly("classify_radial_orbits",field,coordinates,options(chart=forward,inverse=back));
assert(result.coverage_complete==1 && result.orbit_count==2);
assert(result.chart_verified==1 && result.transverse_hyperbolicity_verified==1);
assert(result.least_period_verified==1 && result.period_over_pi=="2");
assert(symzero(result.orbit_embedding(1)-(x-(x^2-y^2)^2))=="proved");
assert(symzero(result.orbit_embedding(2)-y)=="proved");
assert(symzero(result.orbit_embedding(3)-(x^2-y^2))=="proved");
assert(symzero(result.orbit_embedding(4)-(x+y))=="proved");
display(result.text);
mathdisplay(result.radius_squared_intervals);
mathdisplay(result.orbit_embedding);

% A purely imaginary transverse pair leaves coverage unresolved.
record resonant=sympoly("classify_radial_orbits",[-y;x;-2*w;2*z],coordinates);
assert(resonant.coverage_complete==0 && resonant.orbit_count==-2);
