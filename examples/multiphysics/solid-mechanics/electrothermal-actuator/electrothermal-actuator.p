% The terminals are held at 300 K. A 4 V drop over 2 m drives current.
% Use the horizontal centreline as a symmetry plane.
record grid=cadmesh(cadrectangle(0,0,2,0.25),0.085);
record m=mpcomponent(mpmodel("Electrothermal actuator"),"bar",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"supply","boundary",options(box=[0,0,0,0,0.25,0]));
m=mpselect(m,"ground","boundary",options(box=[2,0,0,2,0.25,0]));
m=mpselect(m,"axis","boundary",options(box=[0,0,0,2,0,0]));
m=mpmaterial(m,"conductor","body",options(young_modulus=1e9,poisson_ratio=0));
m=mpphysics(m,"electric_currents","V",options(conductivity=20));
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,initial=300));
m=mpboundary(m,"V","supply","fixed",options(value=4,unit="V"));
m=mpboundary(m,"V","ground","fixed",options(value=0,unit="V"));
m=mpboundary(m,"T","supply","fixed",options(value=300,unit="K"));
m=mpboundary(m,"T","ground","fixed",options(value=300,unit="K"));
m=mpcouple(m,"joule_heating","V","T");

% Pass the computed temperature to mechanics in a sequential study.
m=mpphysics(m,"solid_mechanics","u",options(mode="plane_stress"));
m=mpboundary(m,"u","supply","roller",options(axis="x"));
m=mpboundary(m,"u","axis","roller",options(axis="y"));
m=mpcoupling(m,"thermal_expansion","T","u",options(alpha=2e-5,reference_temperature=300));
record sol=mpsolve(mpstudy(m,"V,T,u",options(order=2)));
record heat=mpresult(sol,"T");

% The heat density is 80 W/m^3. The exact temperature rise is 40*x*(2-x).
% Integrate the thermal strain to get the section-averaged axial motion.
matrix x=reshape(linspace(0,2,51),51,1);
matrix u=mpprobe(sol,[x,0.125*ones(51,1)]);
matrix expected=2e-5*40*((x.^2)-(x.^3)/3);
matrix peak=max(heat.values);
assert(abs(peak(1)-340)<0.1 && abs(heat.joule_power-40)<1e-4);
assert(abs(u(end,1)/expected(end)-1)<0.02);
display("Peak temperature (K) and power (W)",peak(1),heat.joule_power);
display("Final motion and section average (m)",u(end,1),expected(end));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="displacement_x",deformation_scale=150,show_original=false));
% Fit the slender bar to the panel with independent x and y scales.
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Axial motion (m), 150x");
subplot(1,2,2);
% At the same mean temperature, uniform heating would give a straight line.
plot(x,1000*expected(end)*x/2);
hold("on");
plot(x,1000*u(:,1));
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Uniform","Joule heat",options(position=[0.25,0.79],columns=1,font_size=10));
xlabel("x (m)");
ylabel("Axial displacement (mm)");
title("Thermal extension");
