% Manufacture u = g + xyz(1-x-y-z) with nonconstant full-boundary datum g.
% Each coefficient, including 0.1, denotes its exact binary64 value.
matrix vertices=[0,0,0;1,0,0;0,1,0;0,0,1];
matrix cells=[1,2,3,4];
matrix lift=[0,0,0,1; 1,0,0,.1; 0,0,2,1; 1,1,0,1];
matrix lift_gradient=[0,0,0,.1,0,0; 0,1,0,1,0,0; 1,0,0,0,1,0; 0,0,1,0,0,2];

record exact_lift=femsolve3_certified(vertices,cells,options(
    diffusion=2,reaction=3,dirichlet_lift=lift,equilibrated_flux=lift_gradient,
    equilibrated_state=lift,tolerance=.001,max_refinements=0));
assert(exact_lift.field_representation=="exact_lift_plus_p2_correction");
assert(exact_lift.has_certified_bound==1 && exact_lift.certified_energy_bound==0);
assert(norm(exact_lift.correction_dof_values)==0);
assert(exact_lift.dirichlet_lift(2,4)==.1);

matrix flux=[
    0,1,1,1,0,0; 1,0,1,0,1,0; 1,1,0,0,0,1; 1,1,1,-2,-2,-2;
    0,2,1,-1,0,0; 0,1,2,-1,0,0; 2,0,1,0,-1,0; 1,0,2,0,-1,0;
    2,1,0,0,0,-1; 1,2,0,0,0,-1;
    0,0,0,.1,0,0; 0,1,0,1,0,0; 1,0,0,0,1,0; 0,0,1,0,0,2
];
matrix state_witness=[
    1,1,1,1; 2,1,1,-1; 1,2,1,-1; 1,1,2,-1;
    0,0,0,1; 1,0,0,.1; 0,0,2,1; 1,1,0,1
];
record coarse=femsolve3_certified(vertices,cells,options(
    diffusion=2,reaction=3,dirichlet_lift=lift,equilibrated_flux=flux,
    equilibrated_state=state_witness,tolerance=.001,max_refinements=0));
real reference=sqrt(2.0/15120.0+3.0/2494800.0);
assert(coarse.essential_dofs==10 && coarse.has_certified_bound==1);
assert(coarse.certified_energy_bound>=reference-1e-15);
assert(abs(coarse.certified_energy_bound-reference)<1e-13);

record refined=femsolve3_certified(vertices,cells,options(
    diffusion=2,reaction=3,dirichlet_lift=lift,equilibrated_flux=flux,
    equilibrated_state=state_witness,tolerance=.001,max_refinements=4,max_elements=96));
assert(refined.has_certified_bound==1 && refined.elements>1);
assert(refined.certified_energy_bound<coarse.certified_energy_bound);
display("Exact lift-only energy bound",exact_lift.certified_energy_bound);
display("Manufactured initial energy error",reference);
display("Certified initial and refined bounds",coarse.certified_energy_bound,refined.certified_energy_bound);
