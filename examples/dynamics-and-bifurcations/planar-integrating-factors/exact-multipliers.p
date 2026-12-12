% Exact planar integrating factors, inverse Jacobi multipliers and first integrals.
syms x y real;
F = [x;-2*y];
record weighted = sympoly("integrating_factors",F,[x;y],options(degree=1));
assert(weighted.basis_count==1 && weighted.potential_count==1);
assert(symzero(weighted.value(1)-x)=="proved");
assert(symzero(weighted.potentials(1,2)-x^2*y)=="proved");
mathdisplay(weighted.potentials(1,2));

record excluded = sympoly("inverse_jacobi_multipliers",F,[x;y],options(degree=1));
assert(excluded.basis_count==0);
assert(excluded.coverage=="complete_for_declared_polynomial_degree");
record density = sympoly("inverse_jacobi_multipliers",F,[x;y],options(degree=2));
assert(density.basis_count==1 && density.potential_count==0);
assert(symzero(density.value(1)-x*y)=="proved");
symbolic reciprocal = 1/density.value(1);
mathdisplay(reciprocal);

record removable = sympoly("inverse_jacobi_multipliers",[x;0],[x;y],options(degree=1));
assert(removable.potential_count==1);
assert(symzero(removable.potentials(1,2)-y)=="proved");
mathdisplay(removable.potentials(1,2));
