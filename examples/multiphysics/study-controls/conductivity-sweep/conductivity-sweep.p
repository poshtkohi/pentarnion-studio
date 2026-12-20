% How much does a better conductor reduce the hottest temperature?
% The left face of a unit slab is held at 300 K. The right receives
% 12 W/m^2. The remaining edges are insulated.
record grid=cadmesh(cadrectangle(0,0,1,1),0.15);
record m=mpcomponent(mpmodel("Material survey"),"wall",grid);
m=mpselect(m,"bulk","region");
m=mpselect(m,"cold","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"hot","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"lining","bulk");
m=mpparameter(m,"kappa",1,"W/(m*K)");
m=mpphysics(m,"heat_transfer","T",options(conductivity="kappa",initial=300));
m=mpboundary(m,"T","cold","fixed",options(value=300,unit="K"));
m=mpboundary(m,"T","hot","flux",options(value=12,unit="W/m^2"));

% Reuse each solution as the starting guess for the next conductivity.
record study=mpstudy(m,"T");
record sweep=mpsweep(m,"kappa",linspace(1,8,29),study,options(continuation=true));
matrix k_values=sweep.parameters;
matrix stats=sweep.table;
assert(size(k_values,1)==29 && size(k_values,2)==1 && size(stats,1)==29);

% The steady solution is 300 + 12*x/kappa. Check all three temperatures
% and verify that the volumetric source integral excludes the face flux.
matrix mean_error=max(abs(stats(:,1)-(300+6 ./ k_values)));
matrix cold_error=max(abs(stats(:,2)-300));
matrix peak_error=max(abs(stats(:,3)-(300+12 ./ k_values)));
matrix generation=max(abs(stats(:,4)));
assert(mean_error(1)<1e-6 && cold_error(1)<1e-7);
assert(peak_error(1)<1e-6 && generation(1)<1e-9);
display("Conductivity range (W/(m K))",k_values(1),k_values(end));
display("Highest temperature for the first and last material (K)",stats(1,3),stats(end,3));

figure(1);
clf();
subplot(1,2,1);
mpplot(sweep,options(field="T"));
axis([0,1,0,1]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Most conductive slab (K)");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
plot(k_values,stats(:,3)-300);
hold("on");
plot(k_values,stats(:,1)-300);
hold("off");
legend("Peak","Mean",options(location="northeast",columns=1,font_size=10));
xlabel("Conductivity (W/(m K))");
ylabel("Temperature rise (K)");
title("Effect of conductivity");
