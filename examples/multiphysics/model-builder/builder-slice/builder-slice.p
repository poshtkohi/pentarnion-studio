% Pentarnion Model Builder 1
% A 3D block with insulated sides and a 60 K drop over two metres.
record block=cadbox(0,0,0,2,1,1);
record grid=cadmesh(block,0.24);
record m=mpmodel("Thermal section");
m=mpcomponent(m,"part",grid);
m=mpselect(m,"bulk","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,1]));
m=mpselect(m,"right","boundary",options(box=[2,0,0,2,1,1]));
m=mpmaterial(m,"wall","bulk",options(conductivity=2,conductivity_unit="W/(m*K)"));
m=mpfield(m,"T","heat");
m=mpboundary(m,"T","left","fixed",options(value=360,unit="K"));
m=mpboundary(m,"T","right","fixed",options(value=300,unit="K"));
record study=mpstudy(m,"T");
record sol=mpsolve(study);
matrix probe=mpprobe(sol,[1,0.5,0.5]);
assert(abs(probe(1)-330)<1e-6);
display("Centre (K)",probe);
figure(1);
clf();
mpplot(sol);
axis("equal");
figcamera(1,1,options(azimuth=-158,elevation=20));
title("Block temperature (K)");
