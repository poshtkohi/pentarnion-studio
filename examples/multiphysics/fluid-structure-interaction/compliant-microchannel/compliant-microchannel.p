% Water-like liquid over a compliant layer. Geometry is in micrometres.
% The fluid and solid share y=0. A positive pressure pushes the layer down.
record liquid=cadmesh(cadrectangle(0,0,1000,200),40);
record duct=mpcomponent(mpmodel("Microchannel"),"liquid",liquid,
    options(length_unit="um",thickness=150,thickness_unit="um"));
duct=mpselect(duct,"bulk","region");
duct=mpselect(duct,"inlet","boundary",options(box=[0,0,0,0,200,0]));
duct=mpselect(duct,"outlet","boundary",options(box=[1000,0,0,1000,200,0]));
duct=mpselect(duct,"base","boundary",options(box=[0,0,0,1000,0,0]));
duct=mpmaterial(duct,"solution","bulk",options(density=1000,dynamic_viscosity=0.01));
duct=mpphysics(duct,"creeping_flow","flow");

% The backing is bonded to a rigid support. Both ends slide vertically.
record polymer=cadmesh(cadrectangle(0,-100,1000,100),40);
record layer=mpcomponent(mpmodel("Elastic backing"),"polymer",polymer,
    options(length_unit="um",thickness=150,thickness_unit="um"));
layer=mpselect(layer,"body","region");
layer=mpselect(layer,"top","boundary",options(box=[0,0,0,1000,0,0]));
layer=mpselect(layer,"floor","boundary",options(box=[0,-100,0,1000,-100,0]));
layer=mpselect(layer,"left","boundary",options(box=[0,-100,0,0,0,0]));
layer=mpselect(layer,"right","boundary",options(box=[1000,-100,0,1000,0,0]));
layer=mpmaterial(layer,"elastic","body",options(young_modulus=1e4,poisson_ratio=0));
layer=mpphysics(layer,"solid_mechanics","u",options(mode="plane_strain"));
layer=mpboundary(layer,"u","floor","fixed");
layer=mpboundary(layer,"u","left","roller",options(axis="x"));
layer=mpboundary(layer,"u","right","roller",options(axis="x"));

% Equal end pressures give an independent check. With zero Poisson ratio
% the compression is p*h/E, where h is the thickness of the elastic layer.
record quiet=mpboundary(duct,"flow","inlet","pressure",options(value=100));
quiet=mpboundary(quiet,"flow","outlet","pressure",options(value=100));
record rest=mpfsi(quiet,layer,options(fluid_boundary="base",solid_boundary="top",
    order=2,probe=[0.0005,0],absolute_tolerance=1e-12));
real exact=100*100e-6/1e4;
assert(abs(rest.tip(2)+exact)<0.01*exact);
assert(abs(rest.lift+100*1000e-6*150e-6)<1e-9);
display("Static compression, prediction (um)",-1e6*rest.tip(2),1e6*exact);

% A 40 Pa drop drives flow over the deforming floor. The probe position
% is in reference metres. The interface is added automatically by mpfsi.
duct=mpboundary(duct,"flow","inlet","pressure",options(value=120));
duct=mpboundary(duct,"flow","outlet","pressure",options(value=80));
record s=mpfsi(duct,layer,options(fluid_boundary="base",solid_boundary="top",
    order=2,method="aitken",probe=[0.0005,0],absolute_tolerance=1e-12));
assert(s.iterations>1 && s.min_jacobian>0 && s.max_speed>0);
assert(s.tip(2)<0 && s.force_error<1e-12 && s.work_error<1e-15);
display("Peak speed (mm/s), floor compression (um)",1e3*s.max_speed,-1e6*s.tip(2));
display("Coupling iterations, mismatch (m)",s.iterations,s.residual);

figure(1);
clf();
subplot(1,2,1);
mpplot(s,options(quantity="pressure"));
plotstyle(options(context_visible=false,legend_visible=false));
title("Channel pressure (Pa)");
xlabel("x (m)");
ylabel("y (m)");
subplot(1,2,2);
mpplot(s,options(quantity="displacement",scale=30));
plotstyle(options(context_visible=false,legend_visible=false));
title("Wall displacement (m), shape 30x");
xlabel("x (m)");
ylabel("y (m)");
