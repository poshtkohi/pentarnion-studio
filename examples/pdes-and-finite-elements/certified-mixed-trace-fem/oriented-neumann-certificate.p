% u=3*x on the tetrahedron with intercepts (2,1,1).
% Its oblique face has unit outward normal (1,2,2)/3 and flux +1 there.
matrix vertices=[0,0,0;2,0,0;0,1,0;0,0,1];
matrix cells=[1,2,3,4];
matrix boundary_tags=[1,3,4,71; 2,3,4,73];
matrix field_flux=[0,0,0,3,0,0];
record positive=femsolve3_certified(vertices,cells,options(
    boundary=boundary_tags,dirichlet_groups=71,neumann_flux=[73,1],
    equilibrated_flux=field_flux,tolerance=1e-9,max_refinements=0));
assert(positive.has_certified_bound==1 && positive.essential_dofs==6);
assert(positive.certified_energy_bound<1e-10);

% The reflected tetrahedron and permuted cell ordering give outward flux -1.
matrix reflected=[0,0,0;-2,0,0;0,1,0;0,0,1];
record negative=femsolve3_certified(reflected,[3,4,1,2],options(
    boundary=boundary_tags,dirichlet_groups=71,neumann_flux=[73,-1],
    equilibrated_flux=field_flux,tolerance=1e-9,max_refinements=0));
assert(negative.has_certified_bound==1 && negative.certified_energy_bound<1e-10);

% A divergence-free enrichment leaves the mixed problem unchanged.
% Its nonzero defect drives bisection and the boundary checker runs again.
matrix enriched=[
    0,0,0,3,0,0; 0,1,0,0,2,0; 1,1,0,0,-1,0; 0,2,0,0,-2,0;
    0,1,1,0,-4,4; 0,0,1,0,0,-2; 1,0,1,0,0,1; 0,0,2,0,0,2
];
record refined=femsolve3_certified(vertices,cells,options(
    boundary=boundary_tags,dirichlet_groups=71,neumann_flux=[73,1],
    equilibrated_flux=enriched,tolerance=1e-9,max_refinements=1));
assert(refined.has_certified_bound==1 && refined.elements==2);
assert(refined.certified_energy_bound>0);
display("Certified errors for oriented positive and negative flux",positive.certified_energy_bound,negative.certified_energy_bound);
display("Certified mesh after mixed boundary bisection",refined.elements,refined.certified_energy_bound);
