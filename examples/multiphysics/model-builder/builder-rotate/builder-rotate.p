% Pentarnion Model Builder 1
% Rotate the strip about its centre in a uniform external electric field.
real span=3;
record strip=cadbox(-span/2,-0.5,-0.3,span,1,0.6);
record grid=cadmesh(strip,0.22);
record m=mpmodel("Rotate a strip in an electric field");
m=mpcomponent(m,"strip",grid);
m=mpselect(m,"skin","boundary");
% The potential is prescribed on the entire surface in laboratory coordinates.
m=mpunknown(m,"V",options(unit="V",initial="0"));
m=mpweak(m,"V",options(value="0",dx="V_x",dy="V_y",dz="V_z"));
m=mpessential(m,"V","skin","5*x");
record sol=mpweaksolve(m,options(method="newton"));

% The potential span is the gradient times the projected length on the x axis.
matrix extent=strip.bounds;
real expected=5*(extent(4)-extent(1));
matrix high=max(sol.values);
matrix low=min(sol.values);
real measured=high(1)-low(1);
record check_field=mpverify(sol,"5*x");
assert(check_field.max_error<1e-6 && abs(measured-expected)<1e-6);
assert(abs(strip.volume-0.6*span)<1e-8);
display("Length projected onto x (m)",expected/5);
display("Potential span (V)",measured);
figure(1);
clf();
mpplot(sol);
axis("equal");
figcamera(1,1,options(azimuth=-63,elevation=35));
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
title("Potential on the strip (V)");
