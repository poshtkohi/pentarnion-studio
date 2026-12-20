% An affine temperature profile gives an exact test even on a coarse mesh.
% With unit conductivity and capacity, T = 300 + 8*x*exp(-3*t) solves
% the heat equation with a linear sink and decaying input on the right.
record grid=cadmesh(cadrectangle(0,0,1,1),0.18);
record m=mpcomponent(mpmodel("Cooling strip"),"strip",grid);
m=mpselect(m,"bulk","region");
m=mpselect(m,"sink","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"edge","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"solid","bulk");
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,capacity=1,
    initial="300+8*x",source="-3*(T-300)"));
m=mpboundary(m,"T","sink","fixed",options(value=300,unit="K"));
m=mpboundary(m,"T","edge","flux",options(value="8*exp(-3*t)",unit="W/m^2"));

% Request only five snapshots. BDF may take many more steps to obtain them.
matrix frames=[0,0.1,0.3,0.6,1];
record sol=mpsolve(mpstudy(m,"T",options(type="transient",method="bdf",
    adaptive=true,end_time=1,initial_step=1e-5,max_step=0.2,
    rtol=1e-8,atol=1e-9,output_times=frames)));
assert(numel(sol.times)==5 && sol.steps>4);
matrix deviations=max(abs(sol.samples-(300+8*sol.points(:,1)*exp(-3*frames))));
matrix worst=max(deviations);
matrix smallest=min(sol.timesteps);
matrix largest=max(sol.timesteps);
assert(worst(1)<0.001);
assert(smallest(1)>0 && largest(1)>smallest(1)*2 && largest(1)<=0.200001);
assert(numel(sol.timesteps)==sol.steps && numel(sol.orders)==sol.steps);
display("Accepted steps and requested frames",sol.steps,numel(sol.times));
display("Minimum and maximum step (s)",smallest(1),largest(1));
display("Maximum nodal discrepancy (K)",worst(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(frame=3));
axis([0,1,0,1]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Temperature at 0.3 s (K)");
subplot(1,2,2);
mpplot(sol,options(quantity="timestep"));
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Time (s)");
ylabel("Step size (s)");
title("Adaptive time steps");
