% Pentarnion Model Builder 1
% The post marks x = 1 m on its left face. Only the sample enters the oven study.
record post=cadbox(1,1,0,0.25,0.25,1.25);
record sample=cadbox(-1.5,-0.4,0,1,0.8,1);
record grid=cadmesh(sample,0.18);
record m=mpmodel("Move a sample along a temperature gradient");
m=mpcomponent(m,"sample",grid);
m=mpselect(m,"skin","boundary");
% The oven imposes a fixed spatial ramp on the moving sample's surface.
m=mpunknown(m,"T",options(unit="K",initial="300"));
m=mpweak(m,"T",options(value="0",dx="T_x",dy="T_y",dz="T_z"));
m=mpessential(m,"T","skin","300+10*x");
record sol=mpweaksolve(m,options(method="newton"));

% A linear temperature solves Laplace's equation throughout this homogeneous sample.
matrix extent=sample.bounds;
matrix centre=[(extent(1)+extent(4))/2,(extent(2)+extent(5))/2,(extent(3)+extent(6))/2];
matrix temperature=mpprobe(sol,centre);
record check_field=mpverify(sol,"300+10*x");
assert(check_field.max_error<1e-6 && abs(temperature(1)-(300+10*centre(1)))<1e-6);
display("Sample centre (m)",centre);
display("Temperature at centre (K)",temperature(1));
figure(1);
clf();
mpplot(sol);
axis("equal");
figcamera(1,1,options(azimuth=-58,elevation=27));
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
title("Sample temperature in the oven (K)");
