% Stretch the square by 1% and hold both ends. Zero Poisson ratio makes
% u_x=0.01*x and u_y=0 an exact solution at every time.
record grid=cadmesh(cadrectangle(0,0,1,1),0.22);
record m=mpcomponent(mpmodel("Held extension"),"strip",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"polymer","body",options(young_modulus=1000,poisson_ratio=0,density=1));
m=mpphysics(m,"solid_mechanics","u",options(mode="plane_stress"));
m=mpboundary(m,"u","left","fixed");
m=mpboundary(m,"u","right","displacement",options(value=[0.01,0],unit="m"));

% A Maxwell branch carries 60% of the initial stiffness. Its stress
% decays as exp(-t/tau), so its stored energy decays twice as fast.
real fraction=0.6;
real tau=0.25;
record s=mpdynamics(m,options(order=1,times=linspace(0,1,21),initial_x="0.01*x",
    relaxation_fraction=fraction,relaxation_time=tau));
matrix stored=s.energy_history(:,2);
matrix exact=0.05*((1-fraction)+fraction*exp(-2*s.times/tau));
assert(norm(stored-exact)<1e-8);
assert(norm(s.energy_history(:,1))<1e-9);
display("Initial and final stored energy (J)",stored(1),stored(end));

figure(1);
clf();
subplot(1,2,1);
mpplot(s,options(quantity="displacement",scale=10,show_original=true));
plotstyle(options(context_visible=false));
title("Held extension, displacement 10x");
xlabel("x (m)");
ylabel("y (m)");
subplot(1,2,2);
plot(s.times,stored);
plotstyle(options(context_visible=false,line_width=2,legend_visible=false));
title("Relaxation towards 0.02 J");
xlabel("Time (s)");
ylabel("Stored energy (J)");
