% Pentarnion Model Builder 1
% Cut a circular bore out of a square and resolve its curved boundary.
real radius=0.15;
record plate=cadrectangle(0,0,1,1);
record bore=caddisk(0.5,0.5,radius);
record shape=caddifference(plate,bore);
record grid=cadmesh(shape,0.09,options(refine_box=[0.25,0.25,-0.1,0.75,0.75,0.1,0.025]));
record m=mpmodel("Plate with a cooling hole");
m=mpcomponent(m,"plate",grid,options(thickness=0.02,thickness_unit="m"));
m=mpselect(m,"body","region");
m=mpselect(m,"edges","boundary");
m=mpmaterial(m,"metal","body");
m=mpphysics(m,"heat_transfer","T",options(conductivity=5,source=1000,initial=300));
m=mpboundary(m,"T","edges","fixed",options(value=300,unit="K"));
record study=mpstudy(m,"T",options(tolerance=1e-10));
record sol=mpsolve(study);
% Compare heat removal with generation on the polygonal mesh.
matrix removed=-sum(sol.reactions);
assert(abs(shape.area-(1-acos(-1)*radius^2))<1e-8);
assert(abs(removed(1)-1000*grid.measure*0.02)<1e-6 && abs(mpbalance(sol))<1e-6);
matrix x_line=reshape(linspace(0,1,51),51,1);
matrix profile=reshape(mpprobe(sol,[x_line,0.25*ones(51,1)]),51,1);
matrix peak=max(profile);
assert(sol.converged==1 && peak(1)>300);
display("Heat removed (W)",removed(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol);
axis([0,1,0,1]);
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
title("Cut at y = 0.25 m");
