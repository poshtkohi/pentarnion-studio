% A distributed heater and a linear sink first balance exactly.
% The heater is then switched off. Reuse the computed steady state,
% including its nonuniform temperature profile, on the same mesh.
record grid=cadmesh(cadrectangle(0,0,1,1),0.14);
record base=mpcomponent(mpmodel("After shutdown"),"sheet",grid);
base=mpselect(base,"bulk","region");
base=mpmaterial(base,"metal","bulk");
base=mpphysics(base,"heat_transfer","T",options(initial=300,capacity=1,
    conductivity=0.1,source="heater*(1+0.8*cos(pi*x))-(T-300)"));
record on=mpparameter(base,"heater",10,"W/m^3");
record steady=mpsolve(mpstudy(on,"T"));

record off=mpparameter(base,"heater",0,"W/m^3");
record cooling=mpsolve(mpstudy(off,"T",options(type="transient",method="bdf",
    initial_solution=steady,end_time=2,output_times=linspace(0,2,21),
    max_step=0.2,rtol=1e-8,atol=1e-8)));

% Insulated boundaries leave only a linear sink in the integrated
% equation after the switch. Start the reference from the FEM mean.
real start=mpaverage(steady);
matrix means=cooling.stored/cooling.measure;
matrix discrepancy=max(abs(means-(300+(start-300)*exp(-cooling.times))));
matrix jump=max(abs(cooling.samples(:,1)-steady.values));
matrix probes=mpprobe(cooling,[0,0.5;1,0.5]);
assert(start>309 && start<311 && jump(1)<1e-8 && discrepancy(1)<0.0005);
assert(probes(1,1)-probes(1,2)>7 && probes(end,1)-probes(end,2)<0.3);
display("Initial field mismatch (K)",jump(1));
display("Maximum mean cooling error (K)",discrepancy(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(steady);
axis([0,1,0,1]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Before shutdown (K)");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
plot(cooling.times,probes(:,1));
hold("on");
plot(cooling.times,probes(:,2));
plot(cooling.times,means);
hold("off");
legend("Left","Right","Mean",options(location="northeast",columns=1,font_size=10));
xlabel("Time since shutdown (s)");
ylabel("Temperature (K)");
title("Relaxation to ambient");
