% A wall has a 1 m^2 cross-section. Each solid layer is 1 m thick.
% The exposed face loses heat to a 300 K fluid. All other sides are insulated.
record shape=cadfragment(cadbox(0,0,0,2,1,1),cadbox(0,0,0,1,1,1));
record grid=cadmesh(shape,0.24);
assert(grid.interface_count>0);
record m=mpcomponent(mpmodel("Composite wall"),"wall",grid);
m=mpselect(m,"dense","region",options(box=[0,0,0,1,1,1]));
m=mpselect(m,"porous","region",options(box=[1,0,0,2,1,1]));
m=mpselect(m,"hot","boundary",options(box=[0,0,0,0,1,1]));
m=mpselect(m,"exposed","boundary",options(box=[2,0,0,2,1,1]));
m=mpselect(m,"joint","interface");
m=mpmaterial(m,"lining","dense");
m=mpmaterial(m,"insulation","porous");
m=mpproperty(m,"lining","thermal_conductivity",4,"W/(m*K)");
m=mpproperty(m,"insulation","thermal_conductivity",1,"W/(m*K)");

% A single field spans both materials. The conductivity comes from each layer.
m=mpphysics(m,"heat_transfer","T",options(initial=300));
m=mpboundary(m,"T","hot","fixed",options(value=335,unit="K"));
m=mpboundary(m,"T","exposed","robin",options(value=300,unit="K",
    coefficient=2,coefficient_unit="W/(m^2*K)"));
record wall=mpsolve(mpstudy(m,"T"));

% In series, the lining, insulation and film give 0.25+1+0.5 K/W.
real heat_flow=(335-300)/(0.25+1+0.5);
matrix joint=mptrace(wall,"joint");
matrix outside=mptrace(wall,"exposed");
matrix joint_error=max(abs(joint-330));
matrix face_error=max(abs(outside-310));
assert(joint_error(1)<1e-7 && face_error(1)<1e-7);
assert(abs(mpflux(wall,"exposed")-heat_flow)<1e-7);
assert(abs(mpflux(wall,"hot")+heat_flow)<1e-7 && abs(mpbalance(wall))<1e-7);
display("Heat lost to the fluid (W)",mpflux(wall,"exposed"));
display("Joint and exposed face (K)",joint(1),outside(1));

% The external film accounts for the final 10 K drop.
matrix x_m=[0;0.5;1;1.5;2];
matrix section=mpprobe(wall,[0,0.5,0.5;0.5,0.5,0.5;1,0.5,0.5;1.5,0.5,0.5;2,0.5,0.5]);
matrix profile=reshape(section,5,1);
assert(norm(profile-[335;332.5;330;320;310])<1e-7);
figure(1);
clf();
subplot(1,2,1);
mpplot(wall);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=-155,elevation=24));
title("Wall temperature (K)");
subplot(1,2,2);
plot(x_m,profile);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Distance from heater (m)");
ylabel("Temperature (K)");
title("Change in slope at 1 m");
