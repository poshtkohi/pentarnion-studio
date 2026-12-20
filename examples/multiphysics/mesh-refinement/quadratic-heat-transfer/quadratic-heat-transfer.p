% A uniform 12 W/m^3 source heats a unit plate with insulated horizontal edges.
% Keep the geometry fixed to isolate the effect of the field order.
record grid=cadmesh(cadrectangle(0,0,1,1),0.32);
record m=mpcomponent(mpmodel("Warm plate"),"plate",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"solid","body");
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,source=12,initial=300));
m=mpboundary(m,"T","left","fixed",options(value=300,unit="K"));
m=mpboundary(m,"T","right","fixed",options(value=300,unit="K"));
record linear=mpsolve(mpstudy(m,"T",options(type="domains",order=1)));
record sol=mpsolve(mpstudy(m,"T",options(type="domains",order=2)));

% A slice through y=0.5 tests interpolation away from the mesh vertices.
matrix x=linspace(0,1,65);
matrix probes=[reshape(x,65,1),0.5*ones(65,1)];
matrix ref=300+6*x.*(1-x);
matrix err1=abs(mpprobe(linear,probes)-ref);
matrix err2=abs(mpprobe(sol,probes)-ref);
matrix worst=max(err2);
assert(worst(1)<1e-6 && abs(mpaverage(sol)-301)<1e-7);
assert(abs(mpbalance(sol))<1e-6 && norm(err2)<norm(err1));

% Integrate the outward trace on each wall. Each carries half the power.
real left_power=mpflux(sol,"left");
real right_power=mpflux(sol,"right");
assert(abs(left_power-6)<1e-6 && abs(right_power-6)<1e-6);
display("Outward powers at left and right walls (W)",left_power,right_power);
display("P1 and P2 mean temperatures (K)",mpaverage(linear),mpaverage(sol));
display("Largest P2 discrepancy on the slice (K)",worst(1));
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
plot(x,err1);
hold("on");
plot(x,err2);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("P1","P2",options(location="northeast",columns=2,font_size=10));
xlabel("Position (m)");
ylabel("Absolute error (K)");
title("Error across the plate");
