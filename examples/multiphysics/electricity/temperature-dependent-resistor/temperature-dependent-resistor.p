% A voltage source holds this unit cube at a 2 V bias. Its surface
% is thermally insulated. Current can still cross the end faces.
record grid=cadmesh(cadbox(0,0,0,1,1,1),0.32);
record m=mpcomponent(mpmodel("Self-heating resistor"),"block",grid);
m=mpselect(m,"bulk","region");
m=mpselect(m,"hot","boundary",options(box=[0,0,0,0,1,1]));
m=mpselect(m,"ground","boundary",options(box=[1,0,0,1,1,1]));
m=mpmaterial(m,"resistor","bulk");

% Start at electrical equilibrium. Conductivity decreases with temperature.
% The thermal capacity is 1 J/(m^3*K) for this scaled test problem.
m=mpparameter(m,"slope",0.1,"1/K");
m=mpphysics(m,"electric_currents","V",options(initial="2*(1-x)",
    conductivity="1/(1+slope*(T-300))"));
m=mpphysics(m,"heat_transfer","T",options(initial=300,capacity=1,conductivity=1));
m=mpboundary(m,"V","hot","fixed",options(value=2,unit="V"));
m=mpboundary(m,"V","ground","fixed",options(value=0,unit="V"));
m=mpcouple(m,"joule_heating","V","T");
m=mpcouple(m,"temperature_feedback","T","V");
record voltage=mpsolve(mpstudy(m,"V,T",options(type="transient",method="bdf2",
    end_time=2,step=0.025,save_every=4,tolerance=1e-9)));
record heat=mpresult(voltage,"T");

% Spatially uniform heating gives d(theta)/dt=4/(1+0.1*theta).
% Thus theta+0.05*theta^2=4*t, where theta is the rise above 300 K.
matrix rise=mpprobe(heat,[0.5,0.5,0.5])-300;
matrix exact=10*(sqrt(1+0.8*heat.times)-1);
matrix history_error=max(abs(rise-exact));
matrix temperature_error=max(abs(heat.values-300-exact(end)));
matrix voltage_error=max(abs(voltage.values-2*(1-voltage.points(:,1))));
matrix power=sum(voltage.values.*voltage.reactions);
real current=power(1)/2;
assert(history_error(1)<0.002 && temperature_error(1)<0.002);
assert(voltage_error(1)<1e-7 && abs(mpbalance(heat))<1e-7);
assert(current<2 && abs(current-2/sqrt(2.6))<0.001);
assert(abs(heat.joule_power-power(1))<1e-7);
display("Temperature rise (K) and final current (A)",rise(end),current);
display("Largest temperature error (K)",history_error(1));

% Compare with the 8 K rise obtained by keeping conductivity at 1 S/m.
figure(1);
clf();
subplot(1,2,1);
mpplot(voltage);
axis("equal");
figcamera(1,1,options(azimuth=-145,elevation=24));
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
title("Potential at 2 s (V)");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
plot(heat.times,rise);
hold("on");
plot(heat.times,4*heat.times);
hold("off");
legend("Feedback","Constant",options(location="northwest",columns=1,font_size=10));
xlabel("Time (s)");
ylabel("Temperature rise (K)");
title("Conductivity feedback");
