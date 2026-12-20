% Pentarnion Model Builder 1
% Two adjoining solids share one face at z = 1 m.
real k_cap=4;
record base=cadbox(0,0,0,1.5,1,1);
record cap=cadbox(0,0,1,1.5,1,1);
record stack=cadfragment(base,cap);
record grid=cadmesh(stack,0.25);
record m=mpmodel("Two materials in thermal contact");
m=mpcomponent(m,"part",grid);
% Select by extent so the model remains independent of generated tag numbers.
m=mpselect(m,"base","region",options(box=[0,0,0,1.5,1,1]));
m=mpselect(m,"cap","region",options(box=[0,0,1,1.5,1,2]));
m=mpselect(m,"joint","interface",options(box=[0,0,1,1.5,1,1]));
m=mpselect(m,"bottom","boundary",options(box=[0,0,0,1.5,1,0]));
m=mpselect(m,"top","boundary",options(box=[0,0,2,1.5,1,2]));
m=mpmaterial(m,"ceramic","base",options(conductivity=2,conductivity_unit="W/(m*K)"));
m=mpmaterial(m,"glass","cap",options(conductivity=k_cap,conductivity_unit="W/(m*K)"));
m=mpfield(m,"T","heat");
m=mpinterface(m,"T","joint","continuity");
m=mpboundary(m,"T","bottom","fixed",options(value=360,unit="K"));
m=mpboundary(m,"T","top","fixed",options(value=300,unit="K"));
record study=mpstudy(m,"T",options(tolerance=1e-11));
record sol=mpsolve(study);

% Each layer is one metre thick. The two thermal resistances add in series.
real flux=60/(1/2+1/k_cap);
matrix probe=mpprobe(sol,[0.75,0.5,1]);
matrix error_z=max(abs(sol.flux(:,3)-flux));
assert(abs(stack.volume-base.volume-cap.volume)<1e-8 && grid.interface_count>0);
assert(sol.converged==1 && error_z(1)<1e-5);
assert(abs(probe(1)-(360-flux/2))<1e-6);
display("Interface temperature (K)",probe(1));
display("Vertical heat flux (W/m^2)",flux);
figure(1);
clf();
mpplot(sol);
axis("equal");
figcamera(1,1,options(azimuth=-48,elevation=22));
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
title("Temperature through both parts (K)");
