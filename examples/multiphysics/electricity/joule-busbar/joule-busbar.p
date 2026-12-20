% Cut a 40 mm by 30 mm rectangle to leave a 10 mm wide bent busbar.
% A 2 mm thickness converts all planar integrals to physical totals.
record shape=caddifference(cadrectangle(0,0,40,30),cadrectangle(-1,10,31,21));
record grid=cadmesh(shape,1.4);
record m=mpcomponent(mpmodel("Bent busbar"),"metal",grid,
    options(length_unit="mm",thickness=2,thickness_unit="mm"));
m=mpselect(m,"body","region");
m=mpselect(m,"lead","boundary",options(box=[0,0,0,0,10,0]));
m=mpselect(m,"return_end","boundary",options(box=[30,30,0,40,30,0]));
m=mpmaterial(m,"alloy","body");

% A 10 mV bias generates spatially varying losses. Cool both terminals.
m=mpphysics(m,"electric_currents","V",options(selection="body",conductivity=5e7));
m=mpphysics(m,"heat_transfer","T",options(selection="body",conductivity=200,initial=300));
m=mpboundary(m,"V","lead","fixed",options(value=10,unit="mV"));
m=mpboundary(m,"V","return_end","fixed",options(value=0,unit="V"));
m=mpboundary(m,"T","lead","fixed",options(value=300,unit="K"));
m=mpboundary(m,"T","return_end","fixed",options(value=300,unit="K"));
m=mpcouple(m,"joule_heating","V","T");
record volts=mpsolve(mpstudy(m,"V,T",options(tolerance=1e-10)));
record heat=mpresult(volts,"T");

% Nodal reactions give signed current supplies at the prescribed terminals.
% Their dot product with the nodal voltage is the electrical input power.
matrix power=sum(volts.values.*volts.reactions);
matrix sinks=sum(heat.reactions);
matrix peak=max(heat.values);
matrix max_density=max(heat.sources);
assert(abs(heat.measure-1.2e-6)<1e-12 && peak(1)>300);
assert(power(1)>0 && abs(heat.joule_power-power(1))<1e-6);
assert(abs(heat.joule_contact)<1e-9 && abs(heat.joule_bulk+sinks(1))<1e-6);
assert(max_density(1)>heat.joule_bulk/heat.measure);
assert(abs(mpbalance(heat))<1e-6 && abs(mpbalance(volts))<1e-6);
display("Current (A) and peak temperature (K)",power(1)/0.01,peak(1));
display("Electrical input, generated and removed heat (W)",power(1),heat.joule_power,-sinks(1));

% With constant properties, T-300 = sigma*V*(bias-V)/(2*k).
% Check every node against this relation, even around the bend.
matrix expected=300+(5e7/400)*(volts.values.*(0.01-volts.values));
matrix field_error=max(abs(heat.values-expected));
assert(field_error(1)<0.02 && abs(peak(1)-303.125)<0.02);
display("Maximum temperature discrepancy (K)",field_error(1));

% Follow the centreline from the lead, through the bend and up to the return.
matrix path_mm=[0,5;5,5;10,5;15,5;20,5;25,5;30,5;35,5;35,10;35,15;35,20;35,25;35,30];
matrix distance=reshape(0:5:60,13,1);
matrix profile=reshape(mpprobe(heat,path_mm/1000),13,1);
assert(abs(profile(1)-300)<1e-7 && abs(profile(13)-300)<1e-7);
figure(1);
clf();
subplot(1,2,1);
mpplot(heat);
axis([0,0.04,0,0.03]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Busbar temperature (K)");
subplot(1,2,2);
plot(distance,profile-300);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Distance along bend (mm)");
ylabel("Temperature rise (K)");
title("Heating along the centreline");
