% Pentarnion Model Builder 1
record patch_domain=cadrectangle(0,0,1,1);
record grid=cadmesh(patch_domain,0.24);
% A 1 ms inward current pulse excites the sodium and potassium channels.
record sol=mpmembrane(grid,"hodgkin_huxley",options(current=20,onset=1,offset=2,duration=10,dt=0.01));
assert(sol.metrics.spikes==1 && sol.metrics.peak_voltage>40 && sol.metrics.peak_voltage<41);
assert(sol.metrics.minimum_voltage<-75 && sol.metrics.balance_error<1e-8);
display("Spike peak (mV)",sol.metrics.peak_voltage);
display("Afterpotential minimum (mV)",sol.metrics.minimum_voltage);

figure(1);
clf();
subplot(1,2,1);
plot(sol.traces.time_ms,sol.traces.voltage);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Time (ms)");
ylabel("Voltage (mV)");
title("Response to a 1 ms pulse");
subplot(1,2,2);
plot(sol.traces.time_ms,sol.traces.m);
hold("on");
plot(sol.traces.time_ms,sol.traces.h);
plot(sol.traces.time_ms,sol.traces.n);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("m","h","n",options(location="northeast",columns=3,font_size=9));
xlabel("Time (ms)");
ylabel("Gate fraction");
title("Sodium and potassium gates");
