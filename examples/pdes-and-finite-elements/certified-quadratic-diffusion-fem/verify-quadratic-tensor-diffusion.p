% On the unit tetrahedron the homogeneous coarse P2 field is zero.
% A=(1+x^2)I has an inverse Bernstein envelope (1-x^2/2)I.
matrix vertices=[0,0,0;1,0,0;0,1,0;0,0,1];
matrix cells=[1,2,3,4];
matrix tensor=[1,0,0,0,1,0,0,0,0,0];
record result=femsolve3_certified(vertices,cells,options(
    diffusion_quadratic=tensor,physical_flux=[5,0,0,1,0,0],
    forcing_polynomial=[4,0,0,-5],tolerance=0.1,max_refinements=0));
assert(result.diffusion_model=="quadratic_tensor" && result.has_certified_bound==1);
assert(result.forcing_polynomial_verified==1);
assert(abs(result.diffusion_quadratic(5,1)-1)<1e-14);
real moment_bound=sqrt(1/1716-1/5460);
assert(abs(moment_bound-result.certified_energy_bound)<1e-14);
display("Certified energy bound with quadratic diffusion",result.certified_energy_bound);
