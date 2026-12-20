% Pentarnion Model Builder 1
% Smooth out a temperature variation in an insulated square.
record shape=cadrectangle(0,0,1,1);
record grid=cadmesh(shape,0.075);
record m=mpmodel("An insulated plate");
m=mpcomponent(m,"plate",grid,options(thickness=1,thickness_unit="m"));
m=mpselect(m,"body","region");
m=mpmaterial(m,"solid","body",options(conductivity=10,conductivity_unit="W/(m*K)"));
m=mpfield(m,"T","heat",options(initial="300+20*cos(pi*x)",capacity=100,capacity_unit="J/(m^3*K)"));
record study=mpstudy(m,"T",options(type="transient",method="bdf2",end_time=1,step=0.025,save_every=10,tolerance=1e-9,absolute_tolerance=1e-10));
record sol=mpsolve(study);
% Track the warmest point in each saved frame.
matrix seconds=sol.times;
matrix peak=reshape(max(sol.samples),numel(seconds),1);
matrix expected=300+20*exp((-0.1*acos(-1)^2)*seconds);
matrix err=max(abs(peak-expected));
matrix drift=max(abs(sol.stored-sol.stored(1)));
assert(sol.steps==40 && abs(seconds(end)-1)<1e-10);
assert(err(1)<0.4 && drift(1)<1e-6 && peak(1)>peak(end));
display("Saved times (s)",seconds);
display("Peak temperature after one second (K)",peak(end));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol);
axis([0,1,0,1]);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Temperature at 1 s (K)");
subplot(1,2,2);
plot(seconds,peak);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Time (s)");
ylabel("Temperature (K)");
title("Peak across saved frames");
