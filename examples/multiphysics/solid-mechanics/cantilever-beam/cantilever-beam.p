% A uniform downward end traction of 1 kPa acts on a unit-thick beam.
% The 10 by 1 m rectangle is slender enough to test a beam approximation.
record grid=cadmesh(cadrectangle(0,0,10,1),0.30);
record m=mpcomponent(mpmodel("Cantilever"),"beam",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"clamp","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"tip","boundary",options(box=[10,0,0,10,1,0]));
m=mpmaterial(m,"metal","body",options(young_modulus=2e9,poisson_ratio=0.3));
m=mpphysics(m,"solid_mechanics","u",options(mode="plane_stress"));
m=mpboundary(m,"u","clamp","fixed");
m=mpboundary(m,"u","tip","traction",options(value=[0,-1000],unit="Pa"));
record sol=mpsolve(mpstudy(m,"u",options(order=2)));
% Solve on the same mesh with linear displacement for comparison.
record linear=mpsolve(mpstudy(m,"u",options(order=1)));

% Small-deflection Euler-Bernoulli theory gives |v|=P*x^2*(3*L-x)/(6*E*I).
% It omits shear deformation and the local stress field at each end.
matrix x=reshape(linspace(0,10,51),51,1);
matrix displ=mpprobe(sol,[x,0.5*ones(51,1)]);
matrix p1=mpprobe(linear,[x,0.5*ones(51,1)]);
matrix prediction=1000*(x.^2).*(30-x)/(6*2e9*(1/12));
real error_tip=abs(-displ(end,2)/prediction(end)-1);
matrix support=mpforce(sol,"clamp");
assert(sol.converged==1 && error_tip<0.05);
assert(abs(support(1))<1e-3 && abs(support(2)-1000)<1e-3);
display("Downward tip displacement and beam estimate (m)",-displ(end,2),prediction(end));
display("Reaction (N) and relative tip difference",support,error_tip);

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="von_mises",deformation_scale=300,show_original=true));
% Fit the slender strip to the panel with independent x and y scales.
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Von Mises stress (Pa), 300x");
subplot(1,2,2);
plot(x,-1000*p1(:,2));
hold("on");
plot(x,-1000*displ(:,2));
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Linear","Quadratic",options(position=[0.30,0.83],columns=2,font_size=10));
xlabel("Distance along beam (m)");
ylabel("Deflection (mm)");
title("Downward deflection");
