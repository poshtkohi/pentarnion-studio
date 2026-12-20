% A voltage changes immediately when a supply is connected, whereas
% the insulated strip stores heat. Start with a deliberately poor
% voltage guess and a known initial temperature of 300 K.
record grid=cadmesh(cadrectangle(0,0,1,1),0.2);
record m=mpcomponent(mpmodel("Consistent electrothermal start"),"strip",grid);
m=mpselect(m,"bulk","region");
m=mpselect(m,"supply","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"ground","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"alloy","bulk");
m=mpparameter(m,"alpha",0.05,"1/K");
m=mpphysics(m,"electric_currents","V",options(initial=0,
    conductivity="2/(1+alpha*(T-300))"));
m=mpphysics(m,"heat_transfer","T",options(initial=300,capacity=1,conductivity=1));
m=mpboundary(m,"V","supply","fixed",options(value=3,unit="V"));
m=mpboundary(m,"V","ground","fixed",options(value=0,unit="V"));
m=mpcouple(m,"joule_heating","V","T");
m=mpcouple(m,"temperature_feedback","T","V");
record volts=mpsolve(mpstudy(m,"V,T",options(type="transient",method="bdf",
    end_time=1,max_step=0.1,output_times=linspace(0,1,21),
    rtol=1e-8,atol=[1e-9,1e-7])));
record heat=mpresult(volts,"T");

% Before the first time step, enforce current balance while preserving
% the differential field T. The exact potential is 3*(1-x) at every time.
matrix err_v=max(abs(volts.samples(:,1)-3*(1-volts.points(:,1))));
matrix err_t=max(abs(heat.samples(:,1)-300));
assert(err_v(1)<1e-6 && err_t(1)<1e-9);

% With theta = T-300, theta + 0.025*theta^2 = 18*t.
matrix rise=heat.stored/heat.measure-300;
matrix exact=20*(sqrt(1+1.8*heat.times)-1);
matrix temp_error=max(abs(rise-exact));
assert(temp_error(1)<0.001 && abs(heat.joule_power-18/sqrt(2.8))<0.001);
display("Initial potential and temperature errors (V, K)",err_v(1),err_t(1));
display("Maximum temperature discrepancy (K)",temp_error(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(volts,options(frame=1));
axis([0,1,0,1]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Initial potential after correction (V)");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
plot(heat.times,rise);
hold("on");
plot(heat.times,18*heat.times);
hold("off");
legend("Feedback","Constant",options(location="northwest",columns=1,font_size=10));
xlabel("Time (s)");
ylabel("Temperature rise (K)");
title("Reduction in Joule heating");
