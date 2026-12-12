% J=(x^5,0,0) is directly equilibrated with f=-5*x^4.
% For A=(1+x)I the inverse envelope on this tetrahedron is (1-x/2)I.
matrix vertices=[0,0,0;1,0,0;0,1,0;0,0,1];
matrix cells=[1,2,3,4];
matrix flux=[5,0,0,1,0,0];
matrix forcing=[4,0,0,-5];
record result=femsolve3_certified(vertices,cells,options(
    physical_flux=flux,forcing_polynomial=forcing,diffusion_affine=[1,1,0,0],
    tolerance=0.1,max_refinements=0));
assert(result.has_certified_bound==1 && result.forcing_polynomial_verified==1);
assert(result.flux_representation=="physical_polynomial");
real expected=sqrt(1/1716-1/4368);
assert(abs(result.certified_energy_bound-expected)<1e-14);
display("Certified energy bound with a quartic load",result.certified_energy_bound);
