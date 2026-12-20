% Pentarnion Model Builder 1
record patch_domain=cadrectangle(0,0,1,1);
record grid=cadmesh(patch_domain,0.24);
% Closed to open to inactive, with equal rates and no reverse transitions.
record sol=mpmembrane(grid,"markov",options(alpha=0.4,beta=0,inactivate=0.4,recover=0,duration=10,dt=0.01));
% Starting closed, the open probability equals rate*time*exp(-rate*time).
real expected=4*exp(-4);
assert(abs(sol.metrics.final_open-expected)<1e-9 && sol.metrics.probability_error<1e-10);
matrix peak=max(sol.traces.open_probability);
assert(abs(peak(1)-exp(-1))<1e-8);
display("Open fraction at 10 ms",sol.metrics.final_open);
display("Largest probability balance error",sol.metrics.probability_error);

figure(1);
clf();
subplot(1,2,1);
plot(sol.traces.time_ms,sol.traces.closed_probability);
hold("on");
plot(sol.traces.time_ms,sol.traces.open_probability);
plot(sol.traces.time_ms,sol.traces.inactive_probability);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Closed","Open","Inactive",options(location="northeast",font_size=9));
xlabel("Time (ms)");
ylabel("Probability");
title("Channel occupancy");
subplot(1,2,2);
plot(sol.traces.time_ms,sol.traces.voltage);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Time (ms)");
ylabel("Voltage (mV)");
title("Voltage during inactivation");
