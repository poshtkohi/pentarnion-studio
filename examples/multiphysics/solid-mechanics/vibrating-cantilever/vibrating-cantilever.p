% Start a 4 m by 0.5 m beam with a vertical velocity of 0.1 m/s at its tip.
% The quadratic velocity field vanishes, with zero slope, at the clamp.
record grid=cadmesh(cadrectangle(0,0,4,0.5),0.28);
record m=mpcomponent(mpmodel("Vibrating cantilever"),"beam",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"root","boundary",options(box=[0,0,0,0,0.5,0]));
m=mpmaterial(m,"elastic","body",options(young_modulus=1e5,poisson_ratio=0.3,density=10));
m=mpphysics(m,"solid_mechanics","u",options(mode="plane_stress"));
m=mpboundary(m,"u","root","fixed");

% Quadratic elements resolve bending. Rayleigh damping removes energy while
% the generalized-alpha integrator damps poorly resolved high frequencies.
record s=mpdynamics(m,options(order=2,times=linspace(0,4,33),velocity_y="0.1*x*x/16",
    spectral_radius=0.7,mass_damping=0.4,stiffness_damping=0.001));
matrix e=s.energy_history;
assert(e(1,1)>0 && abs(e(1,2))<1e-10);
assert(e(5,2)>0 && e(end,1)+e(end,2)<e(1,1));
display("Energy at release and after 4 s (J)",e(1,1),e(end,1)+e(end,2));

figure(1);
clf();
subplot(1,2,1);
mpplot(mpframe(s,5),options(quantity="displacement",scale=5,show_original=true));
plotstyle(options(context_visible=false));
title("Beam at 0.5 s, displacement 5x");
xlabel("x (m)");
ylabel("y (m)");
subplot(1,2,2);
mpplot(s,options(quantity="energy"));
plotstyle(options(context_visible=false,line_width=2));
title("Exchange of kinetic and strain energy");
xlabel("Time (s)");
ylabel("Energy (J)");
