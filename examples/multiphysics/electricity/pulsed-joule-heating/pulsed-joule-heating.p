% A unit cube has electrical conductivity 2 S/m and heat capacity
% 1 J/(m^3*K). Each 2 V pulse deposits 8 W while it is active.
record grid=cadmesh(cadbox(0,0,0,1,1,1),0.48);
record m=mpcomponent(mpmodel("Pulsed resistor"),"cube",grid);
m=mpselect(m,"bulk","region");
m=mpselect(m,"terminal","boundary",options(box=[0,0,0,0,1,1]));
m=mpselect(m,"ground","boundary",options(box=[1,0,0,1,1,1]));
m=mpmaterial(m,"metal","bulk");
m=mpparameter(m,"bias",0,"V");
m=mpphysics(m,"electric_currents","V",options(conductivity=2));
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,capacity=1,initial=300));
m=mpboundary(m,"V","terminal","fixed",options(value="bias",unit="V"));
m=mpboundary(m,"V","ground","fixed",options(value=0,unit="V"));
m=mpcouple(m,"joule_heating","V","T");

% Three pulses begin 0.4 s apart. Each lasts 0.15 s.
m=mpevent(m,"on",options(time=0.1,period=0.4,parameter="bias",value=2));
m=mpevent(m,"off",options(time=0.25,period=0.4,parameter="bias",value=0));
record voltage=mpsolve(mpstudy(m,"V,T",options(type="transient",method="bdf",
    end_time=1.2,max_step=0.3,rtol=1e-8,atol=[1e-9,1e-7],
    output_times=linspace(0,1.2,25))));
record temperature=mpresult(voltage,"T");
matrix rise=temperature.stored/temperature.measure-300;
matrix expected=[0.1;0.25;0.5;0.65;0.9;1.05];
matrix timing=max(abs(voltage.event_times-expected));
assert(voltage.events==6 && timing(1)<1e-9);

% All boundaries are thermally insulated. Check the energy after
% each pulse and the potential throughout the cube during a pulse.
assert(abs(rise(7)-1.2)<1e-4 && abs(rise(15)-2.4)<1e-4);
assert(abs(rise(end)-3.6)<1e-4 && abs(temperature.joule_power)<1e-7);
matrix error_on=max(abs(voltage.samples(:,4)-2*(1-voltage.points(:,1))));
assert(error_on(1)<1e-6);
display("Switch times (s)",voltage.event_times);
display("Total energy retained by the cube (J)",rise(end)*temperature.measure);

figure(1);
clf();
subplot(1,2,1);
mpplot(voltage,options(frame=4));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=-145,elevation=25));
title("Potential during a pulse (V)");
subplot(1,2,2);
plot(temperature.times,rise);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Time (s)");
ylabel("Temperature rise (K)");
title("Heat retained after three pulses");
