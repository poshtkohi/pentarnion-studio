% Two neighbouring tetrahedra share a cubic face across x=0.
matrix vertices=[0,0,0;1,0,0;0,1,0;0,0,1;-1,0,0];
matrix tetrahedra=[1,2,3,4;1,5,3,4];
matrix polynomial_load=[0,0,0,1;1,0,0,1];
matrix witness=[2,0,0,1,0,0;0,0,0,0.25,0,0];
record report_fem=femsolve3_certified(vertices,tetrahedra,options(order=3,tolerance=10,
    max_refinements=0,reaction_affine=[2,0.5,0,0],forcing_polynomial=polynomial_load,
    physical_flux=witness,rt0_flux=1));
assert(report_fem.has_certified_bound==1 && report_fem.dofs==30 && report_fem.essential_dofs==29);
assert(report_fem.reaction_model=="positive_affine" && report_fem.flux_space=="rt0_hdiv");
assert(report_fem.rt0_coefficients(1,1)==0.25 && report_fem.rt0_coefficients(2,1)==0.25);
assert(abs(report_fem.rt0_coefficients(1,4)-1/6)<1e-14);
assert(abs(report_fem.rt0_coefficients(2,4)+1/6)<1e-14);
display(report_fem.certified_energy_bound);
display(report_fem.rt0_coefficients);
