% Begin from rest. During the first two seconds the mean velocity
% rises smoothly from 0 to 1 m/s. Resolve the beginning of that ramp.
record sol=mpfsibenchmark("FSI2",options(level=0,times=[0,0.002,0.004,0.006],
    absolute_tolerance=1e-13,method="aitken"));
matrix tip_path=sol.tip_history;
matrix pairs=sol.work_history;
assert(numel(sol.times)==4 && sol.min_jacobian>0 && sol.max_speed>0);
assert(norm(pairs(:,1)-pairs(:,2))<1e-12 && sol.force_error<1e-9);
assert(norm(tip_path(:,2))>0);
display("Tip displacement (m)",sol.tip);
display("Drag and lift at startup (N)",sol.drag,sol.lift);
display("Wall velocity mismatch (m/s)",sol.velocity_mismatch);

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="pressure"));
axis("equal");
xlim([0.04,0.78]);
ylim([0,0.41]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Startup pressure (Pa)");
subplot(1,2,2);
plot(1000*sol.times,1e9*tip_path(:,2));
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Time (ms)");
ylabel("Vertical displacement (nm)");
title("First 6 ms at the tip");
