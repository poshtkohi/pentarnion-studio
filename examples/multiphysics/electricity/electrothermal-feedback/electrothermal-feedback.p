% The electrical conductivity falls as the conductor warms.
native function real sigma_law(real T) {
    return 1.0/(1.0+0.01*(T-300.0));
}
record grid=cadmesh(cadbox(0,0,0,2,1,1),0.15);
record m=mpmodel("Electrothermal feedback");
m=mpcomponent(m,"block",grid,options(length_unit="m"));
m=mpselect(m,"bulk","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,1]));
m=mpselect(m,"right","boundary",options(box=[2,0,0,2,1,1]));
m=mpmaterial(m,"conductor","bulk");
m=mpproperty(m,"conductor","electrical_conductivity",@sigma_law,"S/m");
m=mpproperty(m,"conductor","thermal_conductivity",1,"W/(m*K)");
m=mpfield(m,"V","electric",options(initial=2));
m=mpfield(m,"T","heat",options(initial=300));
m=mpboundary(m,"V","left","fixed",options(value=4,unit="V"));
m=mpboundary(m,"V","right","fixed",options(value=0,unit="V"));
m=mpboundary(m,"T","left","fixed",options(value=300,unit="K"));
m=mpboundary(m,"T","right","fixed",options(value=300,unit="K"));
m=mpcouple(m,"joule_heating","V","T");
m=mpcouple(m,"temperature_feedback","T","V");

record full_study=mpstudy(m,"V,T",options(coupling="fully_coupled",jacobian="automatic",
    tolerance=1e-10,absolute_tolerance=1e-12,max_iterations=40));
record split_study=mpstudy(m,"V,T",options(coupling="segregated",jacobian="automatic",
    tolerance=1e-10,absolute_tolerance=1e-12,max_iterations=40));
record sol=mpsolve(full_study);
record other=mpsolve(split_study);
record temp=mpresult(sol,"T");
record other_temp=mpresult(other,"T");
assert(sol.converged==1 && other.converged==1 && abs(sol.measure-2)<1e-9);
matrix voltage_gap=max(abs(sol.values-other.values));
matrix temperature_gap=max(abs(temp.values-other_temp.values));
assert(voltage_gap(1)<1e-6 && temperature_gap(1)<1e-6);

% Compare terminal power, integrated local losses and heat removed at the ends.
matrix points=sol.points;
matrix supply=sol.reactions;
matrix heat_supply=temp.reactions;
% Only the two ends have prescribed reactions. Weight the supply by
% a function that equals one there and zero on the grounded face.
matrix incoming=sum((1-points(:,1)/2).*supply);
matrix total_heat=sum(heat_supply);
real current=incoming(1);
real removed=-total_heat(1);
real watts=4*current;
assert(abs(watts-temp.integral)<1e-6 && abs(removed-watts)<1e-6);
assert(abs(temp.integral-other_temp.integral)<1e-6);
assert(abs(sol.balance)<1e-6 && abs(temp.balance)<1e-6);
assert(abs(other.balance)<1e-6 && abs(other_temp.balance)<1e-6);

% The insulated sides give a 1D reference, 4 = 20*tan(0.1*current).
real exact_current=10*atan(0.2);
real exact_peak=300+100*(sqrt(1.04)-1);
matrix peak=max(temp.values);
assert(current<2 && abs(current-exact_current)<0.01);
assert(abs(peak(1)-exact_peak)<0.25);
display("Fully coupled steps and segregated sweeps",sol.iterations,other.iterations);
display("Maximum voltage (V) and temperature (K) differences",voltage_gap(1),temperature_gap(1));
display("Terminal power, Joule heating and heat removed (W)",watts,temp.integral,removed);
display("Computed and exact current (A)",current,exact_current);
display("Nodal and exact peak temperature (K)",peak(1),exact_peak);
figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(field="V"));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=-158,elevation=20));
title("Electric potential (V)");
subplot(1,2,2);
mpplot(sol,options(field="T"));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,2,options(azimuth=-158,elevation=20));
title("Temperature with feedback (K)");
