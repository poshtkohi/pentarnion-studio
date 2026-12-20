% A rectangular tube has a flexible roof clamped around its rim.
% A pressure pulse drives the liquid along x. Lengths in the CAD model
% are millimetres. Pressure, time and reference probe coordinates use SI.
record lumen=cadmesh(cadbox(0,0,0,20,10,6),4);
record duct=mpcomponent(mpmodel("Pulsatile duct"),"lumen",lumen,options(length_unit="mm"));
duct=mpselect(duct,"bulk","region");
duct=mpselect(duct,"inlet","boundary",options(box=[0,0,0,0,10,6]));
duct=mpselect(duct,"outlet","boundary",options(box=[20,0,0,20,10,6]));
duct=mpselect(duct,"roof","boundary",options(box=[0,0,6,20,10,6]));
duct=mpmaterial(duct,"liquid","bulk",options(density=1000,dynamic_viscosity=0.01));
duct=mpphysics(duct,"laminar_flow","flow");
duct=mpboundary(duct,"flow","inlet","pressure",options(value="0.5*(1-cos(314.1592653589793*t))"));
duct=mpboundary(duct,"flow","outlet","pressure",options(value=0));

% Independently mesh the 2 mm elastic roof. The face named wet coincides
% with the fluid roof. The nodes and triangle numbering need not match.
record cover=cadmesh(cadbox(0,0,6,20,10,2),3.5);
record sheet=mpcomponent(mpmodel("Flexible cover"),"sheet",cover,options(length_unit="mm"));
sheet=mpselect(sheet,"solid","region");
sheet=mpselect(sheet,"wet","boundary",options(box=[0,0,6,20,10,6]));
sheet=mpselect(sheet,"left","boundary",options(box=[0,0,6,0,10,8]));
sheet=mpselect(sheet,"right","boundary",options(box=[20,0,6,20,10,8]));
sheet=mpselect(sheet,"front","boundary",options(box=[0,0,6,20,0,8]));
sheet=mpselect(sheet,"back","boundary",options(box=[0,10,6,20,10,8]));
sheet=mpmaterial(sheet,"elastic","solid",options(young_modulus=5000,poisson_ratio=0.32,density=1200));
sheet=mpphysics(sheet,"solid_mechanics","u",options(mode="3d"));
sheet=mpboundary(sheet,"u","left","fixed");
sheet=mpboundary(sheet,"u","right","fixed");
sheet=mpboundary(sheet,"u","front","fixed");
sheet=mpboundary(sheet,"u","back","fixed");

% Start at rest. Each implicit step couples the wall velocity to the
% fluid traction before the next step is accepted.
record s=mpfsi(duct,sheet,options(fluid_boundary="roof",solid_boundary="wet",
    times=linspace(0,0.02,9),probe=[0.01,0.005,0.006],order=2,
    method="aitken",relaxation=0.25,max_iterations=50,absolute_tolerance=1e-11));
record peak=mpframe(s,5);
assert(peak.iterations>1 && peak.min_jacobian>0 && peak.max_speed>0);
assert(peak.force_error<1e-10 && peak.work_error<1e-14 && peak.tip(3)>0);
display("Centre deflection at peak inlet pressure (um)",1e6*peak.tip(3));
display("Interface force error (N), work error (J)",peak.force_error,peak.work_error);

figure(1);
clf();
subplot(1,2,1);
% Cut through the lumen to see the interior velocity profile.
mpplot(peak,options(clip="below",plane="xz",position=0.005));
plotstyle(options(context_visible=false,legend_visible=false));
title("Speed at 10 ms (m/s)");
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=-42,elevation=26));
subplot(1,2,2);
plot(1000*s.times,1e6*s.tip_history(:,3));
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
title("Centre of the elastic roof");
xlabel("Time (ms)");
ylabel("Deflection (um)");
