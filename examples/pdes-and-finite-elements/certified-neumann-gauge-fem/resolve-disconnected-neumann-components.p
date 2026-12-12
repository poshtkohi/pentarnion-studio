% On two disconnected tetrahedra, f=0 and grad(u)=(3,0,0).
% Pure Neumann data determine the solution only up to one constant per component.
matrix vertices=[0,0,0;2,0,0;0,1,0;0,0,1;4,0,0;6,0,0;4,1,0;4,0,1];
matrix cells=[1,2,3,4;5,6,7,8];
matrix faces=[1,3,4,21;2,3,4,23;5,7,8,31;6,7,8,33];
matrix outward=[21,-3;23,1;31,-3;33,1];
record result=femsolve3_certified(vertices,cells,options(
    boundary=faces,dirichlet_groups=0,neumann_flux=outward,neumann_gauge=1,
    equilibrated_flux=[0,0,0,3,0,0],tolerance=1e-9,max_refinements=0));
assert(result.essential_dofs==0 && result.has_certified_bound==1);
assert(result.field_representation=="p2_modulo_component_constants");
assert(result.neumann_gauge=="one_vertex_per_component");
assert(result.certified_energy_bound<1e-10);
for (row=1:result.dofs) {
    real x=result.dof_coordinates(row,1);
    real expected=3*x;
    if (x>=4) { expected=expected-12; }
    assert(abs(result.dof_values(row,1)-expected)<1e-10);
}
display("Certified energy seminorm bound modulo constants",result.certified_energy_bound);
