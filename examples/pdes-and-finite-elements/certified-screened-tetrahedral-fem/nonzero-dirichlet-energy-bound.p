% On the unit tetrahedron, the exact solution is 2 + x*y*z*(1-x-y-z).
% Its boundary trace is 2. The equilibrated flux is the gradient of the bubble.
matrix vertices=[0,0,0;1,0,0;0,1,0;0,0,1];
matrix cells=[1,2,3,4];
matrix flux=[
    0,1,1,1,0,0; 1,0,1,0,1,0; 1,1,0,0,0,1; 1,1,1,-2,-2,-2;
    0,2,1,-1,0,0; 0,1,2,-1,0,0; 2,0,1,0,-1,0; 1,0,2,0,-1,0;
    2,1,0,0,0,-1; 1,2,0,0,0,-1
];
% The source is built as -2*div(flux) + 3*equilibrated_state.
matrix state_witness=[0,0,0,2; 1,1,1,1; 2,1,1,-1; 1,2,1,-1; 1,1,2,-1];
record coarse=femsolve3_certified(vertices,cells,options(
    diffusion=2,reaction=3,dirichlet=2,equilibrated_flux=flux,equilibrated_state=state_witness,
    tolerance=.001,max_refinements=0));
real reference=sqrt(2.0/15120.0+3.0/2494800.0);
assert(coarse.has_certified_bound==1 && coarse.essential_dofs==10);
assert(coarse.certified_energy_bound>=reference-1e-15);
assert(abs(coarse.certified_energy_bound-reference)<1e-13);

record refined=femsolve3_certified(vertices,cells,options(
    diffusion=2,reaction=3,dirichlet=2,equilibrated_flux=flux,equilibrated_state=state_witness,
    tolerance=.001,max_refinements=4,max_elements=96));
assert(refined.has_certified_bound==1 && refined.elements>1);
assert(refined.certified_energy_bound<coarse.certified_energy_bound);
display("Manufactured initial energy error", reference);
display("Certified initial and refined bounds", coarse.certified_energy_bound, refined.certified_energy_bound);
display("Refinement status", refined.adaptive_status);
