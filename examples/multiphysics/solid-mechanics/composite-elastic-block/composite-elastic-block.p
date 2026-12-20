% Two bonded cubes have a common axial stress and different strains.
% Zero Poisson ratios make a piecewise affine solution exact in 3D.
record block=cadfragment(cadbox(0,0,0,2,1,1),cadbox(0,0,0,1,1,1));
record grid=cadmesh(block,0.30);
record m=mpcomponent(mpmodel("Bonded blocks"),"bar",grid);
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,1]));
m=mpselect(m,"right","region",options(box=[1,0,0,2,1,1]));
m=mpselect(m,"clamp","boundary",options(box=[0,0,0,0,1,1]));
m=mpselect(m,"endface","boundary",options(box=[2,0,0,2,1,1]));
m=mpmaterial(m,"soft","left",options(young_modulus=1e9,poisson_ratio=0));
m=mpmaterial(m,"stiff","right",options(young_modulus=4e9,poisson_ratio=0));
m=mpphysics(m,"solid_mechanics","u",options(mode="3d"));
m=mpboundary(m,"u","clamp","fixed");
m=mpboundary(m,"u","endface","traction",options(value=[1e6,0,0],unit="Pa"));
record sol=mpsolve(mpstudy(m,"u",options(order=1)));

% Integrate strain = stress / modulus on each side of x=1 m.
matrix x=reshape(linspace(0,2,51),51,1);
matrix u=mpprobe(sol,[x,0.5*ones(51,1),0.5*ones(51,1)]);
matrix expected=0.001*x-0.000375*(x-1+abs(x-1));
matrix worst=max(abs(u(:,1)-expected));
matrix stress_error=max(abs(sol.stress(:,1)/1e6-1));
assert(sol.converged==1 && worst(1)<1e-8 && stress_error(1)<1e-5);
display("Joint and end displacement (m)",u(26,1),u(end,1));
display("Relative stress error and stored energy (J)",stress_error(1),sol.strain_energy);
assert(abs(sol.strain_energy/625-1)<1e-5);

figure(1);
clf();
subplot(1,2,1);
mpslice(sol,options(quantity="strain_xx",plane="xy",position=0.5));
figcamera(1,1,options(azimuth=12,elevation=68));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Axial strain at z = 0.5 m");
subplot(1,2,2);
plot(x,1000*u(:,1));
hold("on");
% A reference bar made entirely from the softer material would stretch more.
plot(x,x);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Bonded","All soft",options(position=[0.31,0.82],columns=1,font_size=10));
xlabel("x (m)");
ylabel("Displacement (mm)");
title("Extension across the joint");
