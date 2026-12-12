% Split a skewed tetrahedron at an interior vertex.
matrix vertices=[0,0,0; 2,0,0; 0,1.5,0; 0,0,1; 0.23,0.17,0.18];
matrix cells=[5,3,2,4; 1,5,3,4; 1,2,5,4; 1,2,3,5];

native function real quadratic_load(real x, real y, real z) {
    return -6.0;
}
native function real quadratic_solution(real x, real y, real z) {
    return x*x+y*y+z*z+x-2*y+z+1;
}
record quadratic=femsolve3(vertices,cells,@quadratic_load,
    options(order=2,dirichlet=@quadratic_solution,exact=@quadratic_solution));
assert(quadratic.converged==1 && quadratic.dofs==15 && quadratic.essential_dofs<quadratic.dofs);
assert(quadratic.boundary_elements==4 && size(quadratic.tetrahedra,2)==4);
assert(quadratic.l2_error<1e-10);

native function real zero_load(real x, real y, real z) {
    return 0.0;
}
native function real affine_solution(real x, real y, real z) {
    return x;
}
% Fix x=0 in group 20. The sloping face carries an outward flux in group 71.
matrix tags=[3,1,4,20; 4,2,3,71];
record mixed=femsolve3(vertices,cells,@zero_load,
    options(diffusion=2,boundary=tags,dirichlet_groups=20,
            neumann_flux=[71,6/sqrt(61.0)],exact=@affine_solution));
assert(mixed.converged==1 && mixed.essential_dofs==3);
assert(mixed.l2_error<1e-10);
display("Unstructured P2 L2 error: ",quadratic.l2_error);
display("Unstructured mixed-boundary L2 error: ",mixed.l2_error);
