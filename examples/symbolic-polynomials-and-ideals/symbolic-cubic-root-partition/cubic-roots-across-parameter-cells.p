syms t real;
% The boundaries t = -2 and t = 2 separate one- and three-real-root regions.
symbolic_matrix coefficients=[1;0;-3;t];
record family=sympoly("cubic_root_partition",coefficients,t);
assert(family.cell_count>=5 && family.sample_checks>=3);
mathdisplay(family.value);
mathdisplay(family.rational_samples);

record boundary=sympoly("cubic_root_partition",coefficients,t,options(rhs=2));
symbolic_matrix double_root=boundary.value;
assert(boundary.sample_checks==1 && evalf(double_root(1,2))==2 && evalf(double_root(1,4))==2);

record triple=sympoly("cubic_root_partition",[1;0;0;t],t,options(rhs=0));
symbolic_matrix triple_root=triple.value;
assert(evalf(triple_root(1,2))==1 && evalf(triple_root(1,4))==3);

record degenerate=sympoly("cubic_root_partition",[t;1;0;-1],t,options(rhs=0));
symbolic_matrix quadratic=degenerate.value;
assert(evalf(quadratic(1,1))==2 && evalf(quadratic(1,2))==2);

record excluded=sympoly("cubic_root_partition",[t/t;0;0;t],t,options(rhs=0));
symbolic_matrix pole=excluded.value;
assert(excluded.sample_checks==0 && evalf(pole(1,5))==0);
