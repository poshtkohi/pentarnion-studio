% A right triangle with area 1/2 extruded by one unit makes a triangular prism.
record profile=cadpolygon([0,0;1,0;0,1]);
record prism=cadextrude(profile,0,0,1);
record volume_mesh=cadmesh(prism,0.25);
assert(abs(volume_mesh.measure-0.5)<1e-8);
assert(volume_mesh.boundary_count>0 && size(volume_mesh.boundary,2)==4);

% Choose u=x^2+y^2+z^2 so that -Laplacian(u)=-6.
% A quadratic finite element space can represent this polynomial on straight cells.
native function real load_term(real x,real y,real z) {
    return -6.0;
}
native function real reference_field(real x,real y,real z) {
    return x*x+y*y+z*z;
}
record field_result=femsolve3(volume_mesh.vertices,volume_mesh.cells,@load_term,
    options(boundary=volume_mesh.boundary,order=2,dirichlet=@reference_field,exact=@reference_field));
assert(field_result.converged==1);
assert(field_result.boundary_elements==volume_mesh.boundary_count);
assert(field_result.l2_error<1e-7);
display("Tetrahedra, degrees of freedom",volume_mesh.cell_count,field_result.dofs);
display("L2 error",field_result.l2_error);

% A second load uses two boundary groups. Locate the end faces by their z bounds
% rather than assuming that OpenCASCADE assigns the same numbers after edits.
matrix face_groups=cadgroups(volume_mesh,"boundary");
real bottom_tag=0;
real top_tag=0;
for (face_index=1:size(face_groups,1)) {
    real z_low=face_groups(face_index,5);
    real z_high=face_groups(face_index,8);
    if (abs(z_low)<1e-9 && abs(z_high)<1e-9) {
        bottom_tag=face_groups(face_index,1);
    }
    if (abs(z_low-1)<1e-9 && abs(z_high-1)<1e-9) {
        top_tag=face_groups(face_index,1);
    }
}
assert(bottom_tag>0 && top_tag>0);
record tagged=cadmesh(prism,0.25,options(boundary_map=[bottom_tag,20;top_tag,71]));

% u=z is zero at the base. Its outward flux is one on top and zero on the sides.
native function real no_source(real x,real y,real z) {
    return 0.0;
}
native function real linear_field(real x,real y,real z) {
    return z;
}
record mixed=femsolve3(tagged.vertices,tagged.cells,@no_source,
    options(boundary=tagged.boundary,dirichlet_groups=20,
            neumann_flux=[71,1],exact=@linear_field));
assert(mixed.converged==1 && mixed.l2_error<1e-7);
display("Mixed boundary L2 error",mixed.l2_error);

figure(1);
clf();
cadplot(volume_mesh);
title("Triangular prism for the Poisson solve");
