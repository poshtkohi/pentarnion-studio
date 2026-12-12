% Directional compactification and reconstruction of physical time.
use_algebra("A_gamma",gamma=1);
syms x y z v t tau real;

% The two charts overlap along the outgoing ray (x,y) = (2,6).
record ray = sympoly("compactify_directional",[x^2;x*y],[x;y;z;v;t;tau],
    options(axis=1,direction=1,rhs=symexact([2;6]),overlap_axis=2,overlap_direction=1));
assert(ray.evidence=="exact_identity_checked");
assert(symzero(ray.value(1)+z)=="proved");
assert(symzero(ray.value(2))=="proved");
assert(symzero(ray.value(3)-z)=="proved");
display("An outgoing invariant ray reaches infinity in physical time 1/2.");
mathdisplay(ray);

record shear = sympoly("compactify_directional",[x^2+x*y;x*y+x],[x;y;z;v;t;tau],
    options(axis=1,direction=1,overlap_axis=2,overlap_direction=1));
assert(symzero(shear.value(2)-z+v^2)=="proved");
display("A mixed-degree field has nonzero transverse dynamics on the boundary.");
mathdisplay(shear);

% All five coordinates of the Pentarnion field P' = scalar(P) * P.
syms scalar_state coord_i coord_j coord_k coord_ell radial ratio_i ratio_j ratio_k ratio_ell physical_time chart_clock real;
pentarnion symbolic_state=scalar_state+coord_i*i+coord_j*j+coord_k*k+coord_ell*ell;
pentarnion ordered_field=scalar_state*symbolic_state;
symbolic_matrix coordinate_field=symcomponents(ordered_field);
record all_coordinates=sympoly("compactify_directional",coordinate_field,
    [scalar_state;coord_i;coord_j;coord_k;coord_ell;radial;ratio_i;ratio_j;ratio_k;ratio_ell;physical_time;chart_clock],
    options(axis=1,direction=1,rhs=symexact([2;1;0;0;0])));
assert(all_coordinates.evidence=="exact_identity_checked");
assert(symzero(all_coordinates.value(1)+radial)=="proved");
assert(symzero(all_coordinates.value(6)-radial)=="proved");
display("Five Pentarnion coordinates and the additional physical clock.");
mathdisplay(all_coordinates);
