% Pentarnion Model Builder 1
% Plane stress on a beam of unit depth. Check the resultant support force.
real load_pa=1000;
record beam=cadrectangle(0,0,10,1);
record grid=cadmesh(beam,0.30);
record m=mpmodel("End traction");
m=mpcomponent(m,"beam",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"clamp","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"tip","boundary",options(box=[10,0,0,10,1,0]));
m=mpmaterial(m,"metal","body",options(young_modulus=2e9,poisson_ratio=0.3));
m=mpphysics(m,"solid_mechanics","u",options(mode="plane_stress"));
m=mpboundary(m,"u","clamp","fixed");
m=mpboundary(m,"u","tip","traction",options(value=[0,-load_pa],unit="Pa"));
record study=mpstudy(m,"u",options(order=2));
record sol=mpsolve(study);
matrix support=mpforce(sol,"clamp");
assert(abs(support(2)-load_pa)<1e-3);
display("Clamp reaction (N)",support);
figure(1);
clf();
mpplot(sol,options(quantity="von_mises",deformation_scale=300,show_original=true));
title("Stress on the deflected beam");
