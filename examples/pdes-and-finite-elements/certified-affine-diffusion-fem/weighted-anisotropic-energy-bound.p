% Manufacture u=xyz(1-x-y-z), with tau=grad(u) and exact affine tensor A.
matrix vertices=[0,0,0;1,0,0;0,1,0;0,0,1];
matrix cells=[1,2,3,4];
% Rows multiply 1, x, y, z. Columns are xx, yy, zz, xy, xz, yz.
matrix conductivity=[1,2,3,.25,0,0;1,0,0,.25,0,0;0,1,0,0,0,0;0,0,1,0,0,0];
matrix flux=[
    0,1,1,1,0,0; 1,0,1,0,1,0; 1,1,0,0,0,1; 1,1,1,-2,-2,-2;
    0,2,1,-1,0,0; 0,1,2,-1,0,0; 2,0,1,0,-1,0; 1,0,2,0,-1,0;
    2,1,0,0,0,-1; 1,2,0,0,0,-1
];
record initial=femsolve3_certified(vertices,cells,options(
    diffusion_affine=conductivity,equilibrated_flux=flux,tolerance=.1,max_refinements=0));
assert(initial.diffusion_model=="affine_tensor" && initial.has_certified_bound==1);
assert(initial.diffusion_affine(2,4)==.25);
real reference=sqrt(277/1814400);
assert(initial.certified_energy_bound>=reference-1e-15);
assert(abs(initial.certified_energy_bound-reference)<1e-15);

record refined=femsolve3_certified(vertices,cells,options(
    diffusion_affine=conductivity,equilibrated_flux=flux,tolerance=.001,max_refinements=4));
assert(refined.elements>1 && refined.has_certified_bound==1);
assert(refined.certified_energy_bound<initial.certified_energy_bound);

% A four-entry vector defines the scalar isotropic profile a=1+x.
record isotropic=femsolve3_certified(vertices,cells,options(
    diffusion_affine=[1,1,0,0],equilibrated_flux=flux,tolerance=.1,max_refinements=0));
assert(abs(isotropic.certified_energy_bound-sqrt(19/226800))<1e-15);
display("Initial and refined anisotropic energy bounds",initial.certified_energy_bound,refined.certified_energy_bound);
