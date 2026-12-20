% The horizontal electric field heats the conductor. Heat escapes through
% the upper and lower edges. Conductivity increases with temperature.
record grid=cadmesh(cadrectangle(0,0,1,1),0.17);
record m=mpcomponent(mpmodel("Self-heating sheet"),"sheet",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"supply","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"ground","boundary",options(box=[1,0,0,1,1,0]));
m=mpselect(m,"bottom","boundary",options(box=[0,0,0,1,0,0]));
m=mpselect(m,"top","boundary",options(box=[0,1,0,1,1,0]));
m=mpmaterial(m,"solid","body");
m=mpphysics(m,"electric_currents","V",options(conductivity="1+0.2*(T-300)"));
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,initial=300));
m=mpboundary(m,"V","supply","fixed",options(value=2,unit="V"));
m=mpboundary(m,"V","ground","fixed",options(value=0,unit="V"));
m=mpboundary(m,"T","bottom","fixed",options(value=300,unit="K"));
m=mpboundary(m,"T","top","fixed",options(value=300,unit="K"));
m=mpcouple(m,"joule_heating","V","T");
m=mpcouple(m,"temperature_feedback","T","V");
record study=mpstudy(m,"V,T",options(order=2,tolerance=1e-10));
record voltage=mpsolve(study);
record heat=mpresult(voltage,"T");

% The exact solution is V=2*(1-x), T=295+5*cos(k*(y-0.5))/cos(k/2).
% Integrating the local loss over y gives the total electrical power.
real kappa=sqrt(0.8);
matrix y=heat.points(:,2);
matrix exact=295+5*cos(kappa*(y-0.5))/cos(kappa/2);
real power=8*tan(kappa/2)/kappa;
matrix tdiff=max(abs(heat.values-exact));
matrix vdiff=max(abs(voltage.values-2*(1-voltage.points(:,1))));
assert(tdiff(1)<0.001 && vdiff(1)<0.001);
assert(abs(heat.joule_power-power)<1e-4 && abs(mpbalance(heat))<1e-6);
display("Calculated and analytical power (W)",heat.joule_power,power);
display("Largest temperature error (K)",tdiff(1));
figure(1);
clf();
subplot(1,2,1);
mpplot(heat);
axis([0,1,0,1]);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Temperature in the sheet (K)");
subplot(1,2,2);
matrix row=linspace(0,1,61);
matrix rise=mpprobe(heat,[0.5*ones(61,1),reshape(row,61,1)])-300;
% With conductivity frozen at its initial value, the rise is 2*y*(1-y).
plot(row,rise);
hold("on");
plot(row,2*row.*(1-row));
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Coupled","Frozen",options(position=[0.5,0.22],columns=2,font_size=10));
xlabel("Height (m)");
ylabel("Rise (K)");
title("Effect of conductivity feedback");
