% Pentarnion Model Builder 1
% The residual contains grad(u) dot grad(v) and a sinusoidal source.
record square=cadrectangle(0,0,1,1);
record grid=cadmesh(square,0.065);
record m=mpmodel("Poisson residual");
m=mpcomponent(m,"plate",grid);
m=mpselect(m,"rim","boundary");
m=mpunknown(m,"u",options(initial="0"));
m=mpweak(m,"u",options(value="-2*pi^2*sin(pi*x)*sin(pi*y)",dx="u_x",dy="u_y"));
m=mpessential(m,"u","rim",0);
record sol=mpweaksolve(m,options(method="newton"));
assert(abs(sol.integral-4/acos(-1)^2)<0.01);
display("Integral and exact value",sol.integral,4/acos(-1)^2);
figure(1);
clf();
mpplot(sol);
axis("equal");
title("Poisson solution");
