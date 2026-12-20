% Pentarnion Model Builder 1
% The plate is two metres wide. Its top and bottom edges are insulated.
real hot=350;
record shape=cadrectangle(0,0,2,1);
record grid=cadmesh(shape,0.15);
record m=mpmodel("Steady plate");
m=mpcomponent(m,"plate",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"solid","body",options(conductivity=5,conductivity_unit="W/(m*K)"));
m=mpfield(m,"T","heat");
m=mpboundary(m,"T","left","fixed",options(value=hot,unit="K"));
m=mpboundary(m,"T","right","fixed",options(value=300,unit="K"));
record study=mpstudy(m,"T",options(tolerance=1e-11));
record sol=mpsolve(study);
% Probe the midline. The exact solution is affine for every choice of hot.
matrix x_line=reshape(linspace(0,2,51),51,1);
matrix profile=reshape(mpprobe(sol,[x_line,0.5*ones(51,1)]),51,1);
matrix err=max(abs(profile-(hot+(300-hot)*x_line/2)));
assert(sol.converged==1 && err(1)<1e-6 && abs(sol.balance)<1e-6);
display("Midpoint temperature (K)",profile(26));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol);
axis([0,2,0,1]);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Temperature (K)");
subplot(1,2,2);
plot(x_line,profile);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("x (m)");
ylabel("Temperature (K)");
title("Horizontal midline");
