% A square plate reaches a uniform 350 K. The stress-free state is at 300 K.
record grid=cadmesh(cadrectangle(0,0,1,1),0.20);
record m=mpcomponent(mpmodel("Thermal strain"),"plate",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"bottom","boundary",options(box=[0,0,0,1,0,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"alloy","body",options(young_modulus=2e9,poisson_ratio=0.25));
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,initial=300));
m=mpboundary(m,"T","left","fixed",options(value=350,unit="K"));
record heat=mpsolve(mpstudy(m,"T",options(order=2)));

% Left and bottom rollers suppress rigid motion but allow free expansion.
m=mpphysics(m,"solid_mechanics","u",options(mode="plane_stress"));
m=mpboundary(m,"u","left","roller",options(axis="x"));
m=mpboundary(m,"u","bottom","roller",options(axis="y"));
m=mpcoupling(m,"thermal_expansion","T","u",options(alpha=1e-5,
    reference_temperature=300,solution=heat));
record sol=mpsolve(mpstudy(m,"u",options(order=2)));

% Add another x roller. Restrained thermal expansion produces compression.
record held=mpboundary(m,"u","right","roller",options(axis="x"));
record blocked=mpsolve(mpstudy(held,"u",options(order=2)));
matrix x=reshape(linspace(0,1,41),41,1);
matrix free_u=mpprobe(sol,[x,0.5*ones(41,1)]);
matrix held_u=mpprobe(blocked,[x,0.5*ones(41,1)]);
matrix force=mpforce(blocked,"right");
assert(abs(free_u(end,1)-0.0005)<1e-8 && abs(held_u(end,1))<1e-8);
assert(abs(force(1)/1e6+1)<1e-5);
display("Free axial expansion (m) and reaction when held (N)",free_u(end,1),force(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="displacement",deformation_scale=250,show_original=false));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Free displacement (m), 250x");
subplot(1,2,2);
plot(x,1000*free_u(:,1));
hold("on");
plot(x,1000*held_u(:,1));
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Free expansion","Restrained",options(position=[0.28,0.79],columns=1,font_size=10));
xlabel("x (m)");
ylabel("Axial displacement (mm)");
title("Effect of the extra support");
