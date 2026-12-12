% Exact extrinsic geometry from two rational coordinates.
syms u v real;
symbolic scale=1+u^2+v^2;
symbolic_matrix embedding=[2*u/scale;2*v/scale;(u^2+v^2-1)/scale];
record sphere=sympoly("surface_geometry",embedding,[u;v]);
assert(sphere.surface_status=="verified_on_regular_domain");
assert(symzero(sphere.gaussian_curvature-1)=="proved");
assert(symzero(sphere.mean_curvature_squared-1)=="proved");
mathdisplay(sphere.normal);
mathdisplay(sphere.mean_curvature_vector);

% This map loses rank at the origin, even though its regular image is flat.
record branch=sympoly("surface_geometry",[u^2-v^2;2*u*v;0],[u;v]);
assert(branch.surface_status=="verified_on_regular_domain");
assert(symzero(branch.gaussian_curvature)=="proved");
assert(symzero(branch.determinant-16*(u^2+v^2)^2)=="proved");
display(branch.conditions);

record collapsed=sympoly("surface_geometry",[u;u^2;0],[u;v]);
assert(collapsed.surface_status=="everywhere_singular" && collapsed.has_value==0);