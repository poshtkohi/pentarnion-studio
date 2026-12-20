% A sliding piston compresses a 2 m wide chamber with unit depth.
% Prescribe total displacement from the reference position in metres.
% Side nodes slide vertically. The lower edge remains at y=0.
record grid=cadmesh(cadrectangle(0,0,2,1),0.20);
record m=mpcomponent(mpmodel("Piston motion"),"chamber",grid);
record sol=mpmotion(m,options(times=linspace(0,1,9),
    x="0",y="-0.25*t*y",smoothing="laplace"));

% The new height at time t is 1-0.25*t. Integrate the moving mesh
% independently and compare every reported volume to the exact law.
matrix report=sol.quality_history;
matrix expected=2-0.5*sol.times;
assert(norm(report(:,4)-expected)<1e-8);
assert(abs(sol.min_jacobian-0.75)<1e-8 && sol.gcl_error<1e-9);
display("Final chamber volume (m^3)",sol.measure);
display("Minimum relative Jacobian, geometric balance error",
    sol.min_jacobian,sol.gcl_error);

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(show_mesh=true));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Piston at 1 s");
subplot(1,2,2);
plot(sol.times,report(:,4));
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Time (s)");
ylabel("Volume (m^3)");
title("Chamber volume");
