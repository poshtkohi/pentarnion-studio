% Two sheared tetrahedra share a face with nonzero oriented flux.
matrix vertices=[0,0,0;1,0,0;0,1,0;1,0,1;-1,0,-1];
matrix tetrahedra=[1,2,3,4;1,2,3,5];
matrix boundary_tags=[1,3,4,81;1,3,5,81;2,3,4,82;2,3,5,83];

native function real darcy_source(real x,real y,real z) { return 0.0; }
record mixed_field=femsolve3_darcy(vertices,tetrahedra,@darcy_source,
    options(boundary=boundary_tags,dirichlet_groups=81,neumann_flux=[82,1/sqrt(2);83,3/sqrt(6)]));
assert(mixed_field.converged==1 && mixed_field.dofs==2);
assert(abs(mixed_field.pressure(1,1)+0.25)<1e-12);
assert(abs(mixed_field.pressure(2,1)+0.25)<1e-12);
assert(abs(mixed_field.face_flux(1,1)+0.5)<1e-12);
assert(abs(mixed_field.flux_coefficients(2,3)+1)<1e-12);
assert(abs(mixed_field.cell_balance(1,1))<1e-12 && abs(mixed_field.cell_balance(2,1))<1e-12);
display(mixed_field.pressure);
display(mixed_field.face_flux);
