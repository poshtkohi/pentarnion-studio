% Pentarnion Model Builder 1
% A sphere generates 60 W per cubic metre. A cold cap removes all the heat.
real radius=1;
record ball=cadsphere(0,0,0,radius);
record grid=cadmesh(ball,0.20);
record m=mpmodel("Sphere cooled at one pole");
m=mpcomponent(m,"solid",grid);
m=mpselect(m,"bulk","region");
% Include only triangles whose three vertices lie above the threshold.
m=mpselect(m,"sink","boundary",options(box=[-radius,-radius,0.5*radius,radius,radius,radius]));
m=mpmaterial(m,"ceramic","bulk",options(conductivity=2,conductivity_unit="W/(m*K)",source=60,source_unit="W/m^3"));
m=mpfield(m,"T","heat");
m=mpboundary(m,"T","sink","fixed",options(value=300,unit="K"));
record study=mpstudy(m,"T",options(tolerance=1e-10));
record sol=mpsolve(study);

% The CAD volume is exact. The linear mesh approximates the curved surface.
real exact_volume=4*acos(-1)*radius^3/3;
real power=60*grid.measure;
matrix removed=-sum(sol.reactions);
matrix temperatures=mpprobe(sol,[0,0,-0.7*radius;0,0,0;0,0,0.7*radius]);
assert(abs(ball.volume-exact_volume)<1e-8 && grid.min_quality>0);
assert(sol.converged==1 && abs(removed(1)-power)<1e-6);
assert(temperatures(1)>temperatures(2) && temperatures(2)>temperatures(3));
display("CAD and mesh volumes (m^3)",ball.volume,grid.measure);
display("Generated and removed power (W)",power,removed(1));
display("Centre temperature (K)",temperatures(2));
figure(1);
clf();
mpplot(sol);
axis("equal");
figcamera(1,1,options(azimuth=-48,elevation=22));
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
title("Sphere temperature (K)");
