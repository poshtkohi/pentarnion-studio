% Pull back the Euclidean plane by (x,y) -> (x+y^2,y).
use_algebra("A_gamma",gamma=1);
syms x y real;
symbolic_matrix shear=[1,2*y;2*y,1+4*y^2];
record plane=sympoly("metric_geometry",shear,[x;y]);
assert(plane.flat==1 && plane.verification=="exact_geometry_verified");
assert(symzero(plane.determinant-1)=="proved");
% Connection rows enumerate (upper index, first lower index).
assert(symzero(plane.connection(2,2)-2)=="proved");
mathdisplay(plane.connection);

% Stereographic metric of the unit sphere. Its scalar curvature is 2.
symbolic scale=4/(1+x^2+y^2)^2;
symbolic_matrix sphere_metric=[scale,0;0,scale];
record sphere=sympoly("metric_geometry",sphere_metric,[x;y]);
assert(sphere.flat==0 && sphere.dimension==2);
assert(symzero(sphere.scalar_curvature-2)=="proved");
record check=sympoly("rational_field",sphere.value(1,1)-scale,[x;y]);
assert(symzero(check.value(1,1))=="proved");
mathdisplay(sphere.value);
mathdisplay(sphere.scalar_curvature);
