% Pentarnion Model Builder 1
% A 2 mm long block with a 1 mm square cross section.
real voltage=1;
record shape=cadbox(0,0,0,2,1,1);
record grid=cadmesh(shape,0.25);
record m=mpmodel("Voltage drop");
m=mpcomponent(m,"wire",grid,options(length_unit="mm"));
m=mpselect(m,"body","region");
m=mpselect(m,"terminal","boundary",options(box=[0,0,0,0,1,1]));
m=mpselect(m,"ground","boundary",options(box=[2,0,0,2,1,1]));
m=mpmaterial(m,"metal","body",options(conductivity=10,conductivity_unit="S/m"));
m=mpfield(m,"V","electric");
m=mpboundary(m,"V","terminal","fixed",options(value=voltage,unit="V"));
m=mpboundary(m,"V","ground","fixed",options(value=0,unit="V"));
record study=mpstudy(m,"V",options(tolerance=1e-11));
record sol=mpsolve(study);
% Solver coordinates and probe locations are in metres.
matrix x_line=reshape(linspace(0,0.002,51),51,1);
matrix profile=reshape(mpprobe(sol,[x_line,0.0005*ones(51,1),0.0005*ones(51,1)]),51,1);
matrix err=max(abs(profile-voltage*(1-500*x_line)));
matrix flux_error=max(abs(sol.flux(:,1)-5000*voltage));
assert(sol.converged==1 && abs(sol.measure-2e-9)<1e-16);
assert(err(1)<1e-7 && flux_error(1)<1e-3 && abs(sol.balance)<1e-9);
display("Voltage at the centre (V)",profile(26));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol);
axis("equal");
figcamera(1,1,options(azimuth=-158,elevation=20));
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
title("Electric potential (V)");
subplot(1,2,2);
plot(1000*x_line,profile);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("x (mm)");
ylabel("Potential (V)");
title("Along the centreline");
