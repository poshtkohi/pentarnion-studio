% The interface carries traction in one direction and displacement
% in the other. The flow mesh follows each trial beam shape.
record sol=mpfsibenchmark("FSI1",options(level=0,method="aitken",solver="direct"));
matrix tip_mm=1000*sol.tip;
matrix actual=[tip_mm(1),tip_mm(2),sol.drag,sol.lift];
matrix target=[0.0227,0.8209,14.295,0.7638];
matrix error_percent=zeros(1,4);
for (idx=1:4) {
    error_percent(idx)=100*abs(actual(idx)/target(idx)-1);
    assert(error_percent(idx)<7);
}
assert(sol.force_error<1e-8 && sol.work_error<1e-10);
display("Tip x and y (mm), drag and lift (N)",actual);
display("Relative differences (%)",error_percent);
display("Iterations and interface residual (m)",sol.iterations,sol.residual);

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="speed"));
axis("equal");
xlim([0.04,0.78]);
ylim([0,0.41]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Flow past the beam (m/s)");
subplot(1,2,2);
matrix residuals=sol.history;
matrix iteration_axis=linspace(1,numel(residuals),numel(residuals));
plot(iteration_axis,log10(residuals+1e-18));
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Interface iteration");
ylabel("log10 residual (m)");
title("Coupling convergence");
