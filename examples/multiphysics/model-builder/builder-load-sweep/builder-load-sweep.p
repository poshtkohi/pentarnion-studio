% Pentarnion Model Builder 1
% An insulated slab loses heat only at the left, held at 300 K.
real maximum_load=24;
record shape=cadrectangle(0,0,1,1);
record grid=cadmesh(shape,0.07);
record m=mpmodel("Heating survey");
m=mpcomponent(m,"slab",grid,options(thickness=1,thickness_unit="m"));
m=mpselect(m,"bulk","region");
m=mpselect(m,"cold","boundary",options(box=[0,0,0,0,1,0]));
m=mpmaterial(m,"solid","bulk");
m=mpparameter(m,"heating",1,"W/m^3");
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,source="heating",initial=300));
m=mpboundary(m,"T","cold","fixed",options(value=300,unit="K"));
record study=mpstudy(m,"T");
record sol=mpsweep(m,"heating",linspace(1,maximum_load,13),study,options(continuation=true));
% At the insulated right edge the exact rise is half the source density.
matrix loads=sol.parameters;
matrix stats=sol.table;
matrix peak=stats(:,3);
matrix err=max(abs(peak-(300+loads/2)));
matrix heat_error=max(abs(stats(:,4)-loads));
assert(size(loads,1)==13 && err(1)<0.15 && heat_error(1)<1e-6);
display("Final heating (W/m^3) and peak (K)",loads(end),peak(end));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol);
axis([0,1,0,1]);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Temperature at final load (K)");
subplot(1,2,2);
plot(loads,peak-300);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Heating (W/m^3)");
ylabel("Temperature rise (K)");
title("Peak above 300 K");
