% The coating diffuses only on the top face. The bulk stays uniform.
record grid=cadmesh(cadbox(0,0,0,1,1,1),0.17);
record m=mpmodel("Diffusion along a coating");
m=mpcomponent(m,"cube",grid,options(length_unit="m"));
m=mpselect(m,"bulk","region");
m=mpselect(m,"top","boundary",options(box=[0,0,1,1,1,1]));
m=mpmaterial(m,"medium","bulk");
m=mpfield(m,"u","equation",options(unit="mol/m^3",source_unit="mol/(m^3*s)",
    initial=1,capacity=1,capacity_unit="1"));
m=mpfield(m,"s","equation",options(location="boundary",selection="top",
    unit="mol/m^2",source_unit="mol/(m^2*s)",initial="1+0.5*cos(pi*x)",
    capacity=1,capacity_unit="1"));
m=mpequation(m,"u",options(diffusion="0.1"));
m=mpequation(m,"s",options(diffusion="0.1"));
record study=mpstudy(m,"u,s",options(type="transient",start_time=0,end_time=1,
    step=0.05,method="bdf2",save_every=2,tolerance=1e-10,absolute_tolerance=1e-12));
record sol=mpsolve(study);
record coating=mpresult(sol,"s");
integer saved=size(coating.times,1);
assert(sol.converged==1 && sol.steps==20 && saved==11);
assert(abs(coating.time-1)<1e-12 && abs(coating.measure-1)<1e-9);

% The no-flux cosine mode has amplitude 0.5*exp(-D*pi^2*t).
matrix points=coating.points;
matrix samples=coating.samples;
matrix z_error=max(abs(points(:,3)-1));
real wave_number=acos(-1);
matrix mode_shape=cos(wave_number*points(:,1));
real amplitude=0.5*exp(-0.1*wave_number^2*coating.time);
matrix reference=1+amplitude*mode_shape;
matrix initial_error=max(abs(samples(:,1)-(1+0.5*mode_shape)));
matrix final_error=max(abs(samples(:,saved)-reference));
matrix last_frame_error=max(abs(samples(:,saved)-coating.values));
assert(z_error(1)<1e-10 && initial_error(1)<1e-10);
assert(final_error(1)<0.03 && last_frame_error(1)<1e-10);

% The mesh uses lumped nodal areas. Check its actual initial amount.
matrix amount=coating.stored;
matrix drift=max(abs(amount-amount(1)));
matrix bulk_error=max(max(abs(sol.samples-1)));
matrix exchange_error=max(abs(coating.exchange));
assert(abs(amount(1)-1)<0.01 && drift(1)<1e-8);
assert(bulk_error(1)<1e-9 && exchange_error(1)<1e-12);
display("Exact amplitude at 1 s (mol/m^2)",amplitude);
display("Maximum final concentration error (mol/m^2)",final_error(1));
display("Initial and final surface amounts (mol)",amount(1),amount(saved));
display("Maximum surface inventory drift (mol)",drift(1));

% Use a common colour scale so the decay is visible across panels.
figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(field="s",frame=1));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false,color_limits=[0.5,1.5]));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=-90,elevation=75));
title("Coating at 0 s (mol/m^2)");
subplot(1,2,2);
mpplot(sol,options(field="s",frame=saved));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false,color_limits=[0.5,1.5]));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,2,options(azimuth=-90,elevation=75));
title("Coating at 1 s (mol/m^2)");
