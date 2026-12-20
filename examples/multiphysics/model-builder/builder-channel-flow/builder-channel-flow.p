% Pentarnion Model Builder 1
% Unit viscosity and unit depth. The fully developed velocity is parabolic.
record duct=cadrectangle(0,0,3,1);
record grid=cadmesh(duct,0.22);
record m=mpmodel("Channel");
m=mpcomponent(m,"channel",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"inlet","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"outlet","boundary",options(box=[3,0,0,3,1,0]));
m=mpmaterial(m,"liquid","fluid",options(density=1,dynamic_viscosity=1));
m=mpphysics(m,"creeping_flow","flow");
m=mpboundary(m,"flow","inlet","velocity",options(x="4*y*(1-y)",y="0"));
m=mpboundary(m,"flow","outlet","velocity",options(x="4*y*(1-y)",y="0"));
record study=mpstudy(m,"flow");
record sol=mpsolve(study);
real rate=mpflowrate(sol,"outlet");
assert(abs(rate-2/3)<1e-7);
assert(abs(mpflowrate(sol,"inlet")+rate)<1e-8);
display("Outlet flow rate (m^3/s)",rate);
figure(1);
clf();
mpplot(sol,options(quantity="pressure",vectors="velocity",max_arrows=36));
axis("equal");
title("Pressure and velocity");
