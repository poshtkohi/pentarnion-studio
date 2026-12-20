% For a fixed 1 m square, tension T=8 N/m and areal density rho=4 kg/m^2,
% the first shape is sin(pi*x)*sin(pi*y) and its frequency is exactly 1 Hz.
record grid=cadmesh(cadrectangle(0,0,1,1),0.18);
record m=mpcomponent(mpmodel("Square membrane"),"sheet",grid);
m=mpselect(m,"surface","region");
m=mpselect(m,"rim","boundary");
m=mpmaterial(m,"film","surface",options(density=4));
% Tension selects scalar transverse motion. The first component carries
% a uniform pressure amplitude in Pa for the harmonic study.
m=mpphysics(m,"solid_mechanics","u",options(body_force=[0.04,0]));
m=mpboundary(m,"u","rim","fixed");
record modes=mpdynamics(m,options(type="modal",order=2,tension=8,count=3));
real exact=sqrt(2*8/4)/2;
assert(abs(modes.frequency(1)-exact)<0.01);
display("First three natural frequencies (Hz)",modes.frequency);

% Sweep through the fundamental. Positive damping limits the peak response.
record drive=mpdynamics(m,options(type="harmonic",order=2,tension=8,
    mass_damping=0.3,frequencies=linspace(0.5,1.5,21)));
matrix a=drive.amplitude;
assert(a(11)>a(1) && a(11)>a(end));
display("Peak nodal amplitude at 1 Hz (m)",a(11));

figure(1);
clf();
subplot(1,2,1);
mpplot(mpframe(modes,1),options(quantity="displacement",scale=0));
plotstyle(options(context_visible=false));
title("Fundamental mode");
xlabel("x (m)");
ylabel("y (m)");
subplot(1,2,2);
plot(drive.frequency,1000*a);
plotstyle(options(context_visible=false,line_width=2,legend_visible=false));
title("Response to uniform pressure");
xlabel("Frequency (Hz)");
ylabel("Amplitude (mm)");
