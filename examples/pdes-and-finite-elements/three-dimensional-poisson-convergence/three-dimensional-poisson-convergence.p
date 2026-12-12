% A manufactured solution of -Delta u = f on the unit cube.
native function real cube_exact(real x, real y, real z) {
    return x*(1-x)*y*(1-y)*z*(1-z);
}
native function real cube_load(real x, real y, real z) {
    real a=x*(1-x); real b=y*(1-y); real c=z*(1-z);
    return 2*(a*b+a*c+b*c);
}

record coarse=femsolve3(2,@cube_load,options(order=1,exact=@cube_exact));
record fine=femsolve3(4,@cube_load,options(order=1,exact=@cube_exact));
record quadratic=femsolve3([2,2,2],@cube_load,options(order=2,exact=@cube_exact));

assert(coarse.spatial_dimension==3 && coarse.elements==8 && coarse.dofs==27);
assert(fine.elements==64 && fine.dofs==125);
assert(coarse.converged==1 && fine.converged==1 && quadratic.converged==1);
assert(coarse.has_exact==1 && fine.l2_error>0 && coarse.l2_error/fine.l2_error>3);
assert(quadratic.l2_error<1e-11);
assert(size(fine.hexahedra,2)==8 && size(fine.mesh_vertices,2)==3);
assert(coarse.forcing_cache_key==fine.forcing_cache_key);
display("Q1 coarse and fine L2 errors: ",coarse.l2_error," ",fine.l2_error);
display("Q2 L2 error: ",quadratic.l2_error);

% Apply a nonzero outward flux on x=1 and an essential value on x=0.
native function real zero_load(real x, real y, real z) {
    return 0.0;
}
native function real affine_exact(real x, real y, real z) {
    return x;
}
record mixed=femsolve3(2,@zero_load,options(diffusion=2,dirichlet_faces=[1,0,0,0,0,0],
    neumann_flux=[0,2,0,0,0,0],exact=@affine_exact));
assert(mixed.converged==1 && mixed.essential_dofs==9 && mixed.l2_error<1e-11);
display("Mixed-boundary L2 error: ",mixed.l2_error);
