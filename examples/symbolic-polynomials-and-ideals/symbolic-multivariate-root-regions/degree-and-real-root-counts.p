syms u v real;

% The leading coefficient and discriminant can change on different loci.
symbolic_matrix coefficients=[u;v;0;1];
record family=sympoly("cubic_root_partition",coefficients,[u;v]);
assert(family.parameter_count==2 && family.cell_count>=4 && family.sample_checks>=4);
display(family.text);
mathdisplay(family.value);
mathdisplay(family.rational_samples);

record three=sympoly("cubic_root_partition",coefficients,[u;v],options(rhs=symexactmatrix("[1;-3]")));
record repeated=sympoly("cubic_root_partition",coefficients,[u;v],options(rhs=symexactmatrix("[2;-3]")));
record drop=sympoly("cubic_root_partition",coefficients,[u;v],options(rhs=symexactmatrix("[0;-1]")));
symbolic_matrix three_roots=three.value;
symbolic_matrix double_root=repeated.value;
symbolic_matrix quadratic=drop.value;
assert(evalf(three_roots(1,2))==3 && evalf(double_root(1,4))==2);
assert(evalf(quadratic(1,1))==2 && evalf(quadratic(1,2))==2);

% A rational slice of the parameters certifies the irrational boundary.
record boundary=sympoly("quadratic_root_partition",[1;0;u^2-2],[u;v]);
assert(boundary.cell_count==3 && boundary.feasibility_complete==1);
mathdisplay(boundary.value);

% The original coefficient is undefined on u=v even after cancellation.
record pole=sympoly("quadratic_root_partition",[(u-v)/(u-v);0;1],[u;v],
    options(rhs=symexactmatrix("[2;2]")));
symbolic_matrix excluded=pole.value;
assert(evalf(excluded(1,5))==0 && pole.sample_checks==0);
