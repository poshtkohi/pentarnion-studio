% The exact solution is one. The deliberately different flux witness leaves a known Robin residual.
matrix vertices=[0,0,0;1,0,0;0,1,0;0,0,1];
matrix tetrahedra=[1,2,3,4];
matrix tags=[1,2,3,72;1,2,4,71;1,3,4,71;2,3,4,73];
record robin_model=femsolve3_certified(vertices,tetrahedra,
    options(order=3,boundary=tags,dirichlet_groups=[71,73],dirichlet=1,robin=[72,2,2],
        reaction_affine=[1,1,0,0],forcing_polynomial=[0,0,0,1;1,0,0,1],
        physical_flux=[0,0,0,0,0,1],max_refinements=0,tolerance=1));
assert(robin_model.has_certified_bound==1 && robin_model.robin(1,2)==2);
assert(abs(robin_model.dof_values(1)-1)<1e-9);
assert(abs(robin_model.certified_energy_bound-sqrt(5/12))<1e-9);
display("Certified energy bound with Robin trace",robin_model.certified_energy_bound);
