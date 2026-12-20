% Model one quarter of a 10 m square plate with a 1 m radius hole.
% Reflection across each cut suppresses its normal displacement.
record plate=caddifference(cadrectangle(0,0,5,5),caddisk(0,0,1));
record grid=cadmesh(plate,0.55,options(geometry_order=2,
    refine_box=[0,0,-0.1,1.45,1.45,0.1,0.12]));
record m=mpcomponent(mpmodel("Open hole tension"),"plate",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"vertical","boundary",options(box=[-1e-7,0,0,1e-7,5,0]));
m=mpselect(m,"horizontal","boundary",options(box=[0,-1e-7,0,5,1e-7,0]));
m=mpselect(m,"endface","boundary",options(box=[5,0,0,5,5,0]));
m=mpmaterial(m,"sheet","body",options(young_modulus=2e9,poisson_ratio=0.3));
m=mpphysics(m,"solid_mechanics","u",options(mode="plane_stress"));
m=mpboundary(m,"u","vertical","roller",options(axis="x"));
m=mpboundary(m,"u","horizontal","roller",options(axis="y"));
m=mpboundary(m,"u","endface","traction",options(value=[100000,0],unit="Pa"));
record sol=mpsolve(mpstudy(m,"u",options(order=2)));

% Compare with Kirsch's factor of three for the infinite plate.
% The finite width and the use of cell stresses affect the peak.
matrix peak=max(sol.stress(:,1));
real factor=peak(1)/100000;
matrix support=mpforce(sol,"vertical");
assert(sol.converged==1 && factor>2 && factor<4.5);
assert(abs(support(1)/500000+1)<1e-6);
display("Peak axial stress / applied traction",factor);
display("Reaction on the vertical cut (N)",support);

% Compare with a uniform plate at the same applied stress along y=2.
matrix x=reshape(linspace(0,5,51),51,1);
matrix u=mpprobe(sol,[x,2*ones(51,1)]);
matrix uniform=x*100000/2e9;

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="stress_xx",deformation_scale=500,show_original=false));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Axial stress (Pa), 500x");
subplot(1,2,2);
plot(x,1000*u(:,1));
hold("on");
plot(x,1000*uniform);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("With hole","Intact",options(position=[0.36,0.84],columns=2,font_size=10));
xlabel("x (m)");
ylabel("Axial displacement (mm)");
title("Extension at y = 2 m");
