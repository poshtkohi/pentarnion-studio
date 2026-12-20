% Pentarnion Model Builder 1
% The cutter passes through both flat faces. Adjust its width in metres.
real width=1;
record plate=cadbox(0,0,0,3,2,0.5);
record cutter=cadbox(1.5-width/2,0.5,-0.1,width,1,0.7);
record frame=caddifference(plate,cutter);
record grid=cadmesh(frame,0.23);
record m=mpmodel("Conduction around a window");
m=mpcomponent(m,"part",grid);
m=mpselect(m,"bulk","region");
m=mpselect(m,"lower","boundary",options(box=[0,0,0,3,2,0]));
m=mpselect(m,"upper","boundary",options(box=[0,0,0.5,3,2,0.5]));
m=mpmaterial(m,"conductor","bulk",options(conductivity=2,conductivity_unit="S/m"));
m=mpfield(m,"V","electric");
m=mpboundary(m,"V","lower","fixed",options(value=1,unit="V"));
m=mpboundary(m,"V","upper","fixed",options(value=0,unit="V"));
record study=mpstudy(m,"V",options(tolerance=1e-11));
record sol=mpsolve(study);

% The aperture reduces the conducting area. All vertical walls are insulated.
real section=3*2-width*1;
real expected=2*section/0.5;
real current=mpflux(sol,"upper");
assert(abs(frame.volume-0.5*section)<1e-8 && abs(grid.measure-frame.volume)<1e-8);
assert(sol.converged==1 && abs(current-expected)<1e-6);
assert(abs(mpaverage(sol)-0.5)<1e-7);
display("Conducting area (m^2)",section);
display("Outlet current (A)",current);
figure(1);
clf();
mpplot(sol);
axis("equal");
figcamera(1,1,options(azimuth=-65,elevation=46));
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
title("Potential across the frame (V)");
