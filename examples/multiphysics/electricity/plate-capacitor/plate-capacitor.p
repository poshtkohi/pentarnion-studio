% Two square electrodes, each 10 mm on a side, enclose a 4 mm gap.
% The side walls have zero normal displacement. This omits fringing.
record grid=cadmesh(cadbox(0,0,0,4,10,10),2);
record m=mpcomponent(mpmodel("Parallel plates"),"gap",grid,options(length_unit="mm"));
m=mpselect(m,"bulk","region");
m=mpselect(m,"positive","boundary",options(box=[0,0,0,0,10,10]));
m=mpselect(m,"ground","boundary",options(box=[4,0,0,4,10,10]));
m=mpmaterial(m,"dielectric","bulk");
real permittivity=1.77e-11;
real gap=0.004;
real area=1e-4;
real bias=20;
m=mpphysics(m,"electrostatics","phi",options(permittivity=permittivity,charge_density=0));
m=mpboundary(m,"phi","positive","fixed",options(value=bias,unit="V"));
m=mpboundary(m,"phi","ground","fixed",options(value=0,unit="V"));

% The residual is measured in coulombs. Use a scale below the plate charge.
record phi=mpsolve(mpstudy(m,"phi",options(tolerance=1e-10,absolute_tolerance=1e-20)));
real charge=-mpflux(phi,"positive");
real capacitance=charge/bias;
real expected=permittivity*area/gap;
assert(abs(capacitance/expected-1)<1e-7);
assert(abs((charge-mpflux(phi,"ground"))/charge)<1e-7);
assert(abs(mpbalance(phi))<1e-17);
matrix position=phi.points;
matrix error_v=max(abs(phi.values-bias*(1-position(:,1)/gap)));
assert(error_v(1)<1e-7);

% For linear material the charging energy is one half of Q times V.
matrix terminal=sum(phi.values.*phi.reactions);
real energy=0.5*terminal(1);
assert(abs(energy/(0.5*expected*bias^2)-1)<1e-7);
display("Capacitance (pF), positive charge (pC)",capacitance*1e12,charge*1e12);
display("Energy stored (pJ)",energy*1e12);

% Reconstruct the energy curve along a quasi-static charging path.
matrix voltage=reshape(0:0.5:20,41,1);
matrix stored=(0.5e12*capacitance)*(voltage.*voltage);
figure(1);
clf();
subplot(1,2,1);
mpplot(phi);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=-157,elevation=26));
title("Potential in dielectric (V)");
subplot(1,2,2);
plot(voltage,stored);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Bias (V)");
ylabel("Stored energy (pJ)");
title("Energy from capacitance");
