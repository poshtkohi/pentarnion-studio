% Two thermal layers occupy the same footprint, with independent meshes.
% Each layer has unit volume and volumetric heat capacity 1 J/(m^3 K).
record plate=cadrectangle(0,0,1,1);
record fine=cadmesh(plate,0.13);
record coarse=cadmesh(plate,0.23);
record m=mpcomponent(mpmodel("Two thermal layers"),"upper",fine);
m=mpunknown(m,"hot",options(unit="K",initial="340+20*(x-0.5)"));
m=mpweak(m,"hot",options(value="hot_t",dx="0.03*hot_x",dy="0.03*hot_y"));

m=mpcomponent(m,"lower",coarse);
m=mpunknown(m,"cold",options(unit="K",initial="290"));
m=mpweak(m,"cold",options(value="cold_t",dx="0.03*cold_x",dy="0.03*cold_y"));

% Project the upper temperature onto the lower mesh. Return the heat load
% by the transpose of the same map so that neither layer creates heat.
m=mplink(m,"hot","cold",options(mode="exchange",rate=2));
record s=mpweaksolve(m,options(times=linspace(0,1,21),method="newton"));
record lower=mpresult(s,"cold");
matrix energy=s.integrals+lower.integrals;
assert(norm(energy-630)<1e-6);
assert(norm(s.link_defects)<1e-7);
assert(abs(s.link_rates(1)-100)<1e-6);

% With equal capacities the mean gap decays at 4/s. Backward Euler
% reduces it by 1/(1+4*0.05) per step, independently of the two meshes.
real predicted=50/(1+4*0.05)^20;
assert(abs(s.integral-lower.integral-predicted)<1e-6);
display("Final gap and time-discrete prediction (K)",s.integral-lower.integral,predicted);
display("Initial and final total energy (J)",energy(1),energy(end));

figure(1);
clf();
subplot(1,2,1);
mpplot(s);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Upper layer at 1 s (K)");
subplot(1,2,2);
plot(s.times,s.integrals);
hold("on");
plot(s.times,lower.integrals);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Upper","Lower",options(position=[0.72,0.77],font_size=10));
xlabel("Time (s)");
ylabel("Mean temperature (K)");
title("Approach to equilibrium");
