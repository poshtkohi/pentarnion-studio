% Unit-radius cylinder, length 2 m, with insulated lateral wall.
record rod=cadcylinder(0,0,0,1,2);
record flat=cadmesh(rod,0.46);
record grid=cadmesh(rod,0.46,options(geometry_order=2));
record m=mpcomponent(mpmodel("Axial current"),"rod",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"bottom","boundary",options(box=[-1.01,-1.01,-1e-8,1.01,1.01,1e-8]));
m=mpselect(m,"top","boundary",options(box=[-1.01,-1.01,1.999999,1.01,1.01,2.000001]));
m=mpmaterial(m,"wire","body");
m=mpphysics(m,"electric_currents","V",options(conductivity=2));
m=mpboundary(m,"V","bottom","fixed",options(value=10,unit="V"));
m=mpboundary(m,"V","top","fixed",options(value=0,unit="V"));
record sol=mpsolve(mpstudy(m,"V",options(order=2)));

% On an ideal cylinder the field is axial. Its normal component on the
% insulated curved wall vanishes. The outgoing current is 10*pi A.
real exact=10*acos(-1);
real current=mpflux(sol,"top");
assert(abs(grid.measure-rod.volume)<abs(flat.measure-rod.volume));
assert(abs(current/exact-1)<0.03 && abs(mpaverage(sol)-5)<0.03);
display("CAD, flat and curved volumes (m^3)",rod.volume,flat.measure,grid.measure);
display("Computed and expected current (A)",current,exact);

% Compare two lines at unequal radii against the analytical voltage.
matrix z=linspace(0.02,1.98,41);
matrix axial=mpprobe(sol,[zeros(41,2),reshape(z,41,1)]);
matrix edge=mpprobe(sol,[0.85*ones(41,1),zeros(41,1),reshape(z,41,1)]);
matrix reference=10-5*z;
assert(norm(axial-reference)<0.1 && norm(edge-reference)<0.2);
figure(1);
clf();
subplot(1,2,1);
mpplot(sol);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=-48,elevation=24));
title("Voltage (V)");
subplot(1,2,2);
% The voltage profiles are nearly identical. Plot signed deviations in mV.
plot(z,1000*(axial-reference));
hold("on");
plot(z,1000*(edge-reference));
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Axis","Near wall",options(location="northeast",columns=1,font_size=10));
xlabel("Axial position (m)");
ylabel("Signed error (mV)");
title("Deviation from the axial profile");
