% Plane-strain bending at a Poisson ratio very close to one half.
% Reuse the same triangles, boundary conditions and moduli in all three runs.
record grid=cadmesh(cadrectangle(0,0,4,1),0.31);
record base=mpcomponent(mpmodel("Soft cantilever"),"beam",grid);
base=mpselect(base,"body","region");
base=mpselect(base,"wall","boundary",options(box=[0,0,0,0,1,0]));
base=mpselect(base,"endface","boundary",options(box=[4,0,0,4,1,0]));
base=mpmaterial(base,"soft","body",options(young_modulus=1e6,poisson_ratio=0.4999));

record prim=mpphysics(base,"solid_mechanics","u",options(mode="plane_strain",formulation="displacement"));
prim=mpboundary(prim,"u","wall","fixed");
prim=mpboundary(prim,"u","endface","traction",options(value=[0,-100],unit="Pa"));
record linear=mpsolve(mpstudy(prim,"u",options(order=1)));
% This control keeps the mixed study's displacement order, without pressure.
record quadratic=mpsolve(mpstudy(prim,"u",options(order=2)));

% Quadratic displacement paired with a continuous linear pressure field.
record m=mpphysics(base,"solid_mechanics","u",options(mode="plane_strain",formulation="mixed"));
m=mpboundary(m,"u","wall","fixed");
m=mpboundary(m,"u","endface","traction",options(value=[0,-100],unit="Pa"));
record sol=mpsolve(mpstudy(m,"u",options(order=2)));
matrix x=reshape(linspace(0,4,41),41,1);
matrix d1=mpprobe(linear,[x,0.5*ones(41,1)]);
matrix dq=mpprobe(quadratic,[x,0.5*ones(41,1)]);
matrix d2=mpprobe(sol,[x,0.5*ones(41,1)]);
assert(linear.converged==1 && sol.converged==1 && numel(sol.pressure)>0);
assert(quadratic.converged==1 && d2(end,2)<d1(end,2) && d1(end,2)<0);
assert(dq(end,2)<0 && abs(dq(end,2)-d2(end,2))<abs(d1(end,2)-d2(end,2)));
matrix support=mpforce(sol,"wall");
assert(abs(support(2)-100)<1e-3);
display("Downward tip motion (m), P1, P2 and mixed",-d1(end,2),-dq(end,2),-d2(end,2));
display("Mixed pressure unknowns and reaction (N)",numel(sol.pressure),support);

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="displacement",deformation_scale=20,show_original=false));
% Fit the beam to the panel with independent x and y scales.
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Mixed displacement (m), 20x");
subplot(1,2,2);
plot(x,-1000*d1(:,2));
hold("on");
plot(x,-1000*dq(:,2));
plot(x,-1000*d2(:,2));
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("P1","P2","Mixed",options(position=[0.33,0.84],columns=3,font_size=10));
xlabel("x (m)");
ylabel("Deflection (mm)");
title("Effect of the formulation");
