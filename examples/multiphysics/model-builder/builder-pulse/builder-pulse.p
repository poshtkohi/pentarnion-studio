% Pentarnion Model Builder 1
% Ramp up the inflow from rest. The pressure outlet fixes the datum.
record duct=cadrectangle(0,0,3,1);
record grid=cadmesh(duct,0.22);
record m=mpmodel("Channel");
m=mpcomponent(m,"channel",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"inlet","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"outlet","boundary",options(box=[3,0,0,3,1,0]));
m=mpmaterial(m,"liquid","fluid",options(density=1,dynamic_viscosity=1));
m=mpphysics(m,"laminar_flow","flow");
m=mpboundary(m,"flow","outlet","pressure",options(value=0));
m=mpboundary(m,"flow","inlet","velocity",options(x="4*y*(1-y)*(1-exp(-8*t))",y="0"));
matrix times=linspace(0,1,21);
record study=mpstudy(m,"flow",options(type="transient",times=times,scheme="bdf2",step=0.025,method="newton",tolerance=1e-7));
record sol=mpsolve(study);
real rate=mpflowrate(sol,"outlet");
assert(abs(rate-2*(1-exp(-8))/3)<1e-5);
assert(numel(sol.times)==21);
display("Outlet rate at 1 s (m^3/s)",rate);
figure(1);
clf();
mpplot(sol,options(quantity="speed",vectors="velocity",max_arrows=36));
axis("equal");
title("Speed after one second");
