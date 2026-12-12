% A polynomial equilibrium flux supplies a bound for quadratic tetrahedral FEM.
matrix vertices=[0,0,0; 1,0,0; 0,1,0; 0,0,1];
matrix cells=[1,2,3,4];
matrix tags=[1,2,3,71; 1,2,4,71; 1,3,4,73; 2,3,4,73];

% tau=grad(x*y*z*(1-x-y-z)). Each row lists three degrees and three coefficients.
matrix flux=[0,1,1,1,0,0; 1,0,1,0,1,0; 1,1,0,0,0,1;
       1,1,1,-2,-2,-2; 0,2,1,-1,0,0; 0,1,2,-1,0,0;
       2,0,1,0,-1,0; 1,0,2,0,-1,0; 2,1,0,0,0,-1; 1,2,0,0,0,-1];
record initial=femsolve3_certified(vertices,cells,
    options(boundary=tags,equilibrated_flux=flux,tolerance=0.01,max_refinements=0));
real initial_energy=sqrt(1.0/15120);
assert(initial.has_certified_bound==1 && initial.adaptive_status=="tolerance_reached");
assert(abs(initial.certified_energy_bound-initial_energy)<1e-13);

record study=femsolve3_certified(vertices,cells,
    options(boundary=tags,equilibrated_flux=flux,tolerance=1e-8,max_refinements=5,max_elements=96));
assert(study.order==2 && study.elements>1 && study.has_certified_bound==1);
assert(study.certified_energy_bound<initial.certified_energy_bound);
assert(size(study.cell_energy_bounds,1)==study.elements);
display("Initial energy-error bound: ",initial.certified_energy_bound);
display("Refined energy-error bound: ",study.certified_energy_bound);
display("Stop condition: ",study.adaptive_status);
