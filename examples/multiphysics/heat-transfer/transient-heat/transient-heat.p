% The walls are insulated. Temperature smooths out while energy is conserved.
record grid=cadmesh(cadrectangle(0,0,1,1),0.065);
record m=mpmodel("Diffusion of a thermal mode");
m=mpcomponent(m,"plate",grid,options(length_unit="m",thickness=1,thickness_unit="m"));
m=mpselect(m,"body","region");
m=mpmaterial(m,"solid","body",options(conductivity=10,conductivity_unit="W/(m*K)"));
m=mpfield(m,"T","heat",options(initial="300+20*cos(pi*x)",capacity=100,capacity_unit="J/(m^3*K)"));

% A uniform implicit step of 0.025 s, retaining every tenth step.
record study=mpstudy(m,"T",options(type="transient",method="bdf2",end_time=1,
    step=0.025,save_every=10,tolerance=1e-9,absolute_tolerance=1e-10));
record sol=mpsolve(study);
matrix seconds=sol.times;
matrix temperatures=sol.samples;
assert(sol.steps==40 && size(seconds,1)==5 && sol.time==1);
matrix positions=sol.points;
real pi_value=acos(-1);
matrix mode=20*cos(pi_value*positions(:,1));
matrix reference=300+exp(-0.1*pi_value^2)*mode;
matrix start_error=max(abs(temperatures(:,1)-(300+mode)));
matrix end_error=max(abs(sol.values-reference));
matrix energy=sol.stored;
matrix drift=max(abs(energy-energy(1)));
assert(start_error(1)<1e-9 && end_error(1)<0.3 && drift(1)<1e-6);
assert(abs(sol.balance)<1e-6);
display("Maximum error after 1 s (K)",end_error(1));
display("Maximum change in stored heat (J)",drift(1));

% Use the same colour limits so that the decrease in amplitude is visible.
figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(frame=1));
axis([0,1,0,1]);
plotstyle(options(color_limits=[280,320],legend_visible=false,context_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Initial temperature (K)");
subplot(1,2,2);
mpplot(sol);
axis([0,1,0,1]);
plotstyle(options(color_limits=[280,320],legend_visible=false,context_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Temperature at 1 s (K)");
