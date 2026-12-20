% Pentarnion Model Builder 1
% A square conducting pad carries current between its two broad faces.
real side=1;
record pad=cadbox(-side/2,-side/2,-side/4,side,side,side/2);
% Recompute the electrode locations and element size after every uniform scaling.
matrix extent=pad.bounds;
real thickness=extent(6)-extent(3);
record grid=cadmesh(pad,thickness/4);
record m=mpmodel("Scale a conducting pad");
m=mpcomponent(m,"pad",grid);
m=mpselect(m,"bulk","region");
m=mpselect(m,"lower","boundary",options(box=[extent(1),extent(2),extent(3),extent(4),extent(5),extent(3)]));
m=mpselect(m,"upper","boundary",options(box=[extent(1),extent(2),extent(6),extent(4),extent(5),extent(6)]));
m=mpmaterial(m,"conductor","bulk",options(conductivity=2,conductivity_unit="S/m"));
m=mpfield(m,"V","electric");
m=mpboundary(m,"V","lower","fixed",options(value=1,unit="V"));
m=mpboundary(m,"V","upper","fixed",options(value=0,unit="V"));
record study=mpstudy(m,"V",options(tolerance=1e-11));
record sol=mpsolve(study);

% Area grows quadratically with scale and thickness grows linearly.
real section=(extent(4)-extent(1))*(extent(5)-extent(2));
real expected=2*section/thickness;
real current=mpflux(sol,"upper");
assert(sol.converged==1 && abs(current-expected)<1e-6);
assert(abs(grid.measure-section*thickness)<1e-8 && abs(mpaverage(sol)-0.5)<1e-7);
display("Thickness (m)",thickness);
display("Conducting area (m^2)",section);
display("Outlet current (A)",current);
figure(1);
clf();
mpplot(sol);
axis("equal");
figcamera(1,1,options(azimuth=-55,elevation=32));
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
title("Potential through the pad (V)");
