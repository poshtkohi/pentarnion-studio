% A dielectric with uniform space charge lies between two 2 mm plates.
% Run on a sequence of uniformly refined tetrahedral meshes.
real gap=0.004;
real epsilon_d=1.77e-11;
real density=16*epsilon_d/(gap^2);
record grid=cadmesh(cadbox(0,0,0,4,2,2),1.8);
record m=mpcomponent(mpmodel("Space charge"),"gap",grid,options(length_unit="mm"));
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,2,2]));
m=mpselect(m,"right","boundary",options(box=[4,0,0,4,2,2]));
m=mpmaterial(m,"dielectric","body");
m=mpphysics(m,"electrostatics","phi",options(permittivity=epsilon_d,charge_density=density));
m=mpboundary(m,"phi","left","fixed",options(value=10,unit="V"));
m=mpboundary(m,"phi","right","fixed",options(value=0,unit="V"));
record study=mpstudy(m,"phi",options(tolerance=1e-10,absolute_tolerance=1e-21));
record sol=mpconvergence(study,options(refinement="uniform",levels=3,
    min_levels=3,spatial_rtol=0.01,max_elements=20000,indicator="residual",
    field="phi",quantity="mean"));
matrix history=sol.spatial_history;
assert(sol.spatial_levels==3 && history(end,2)>history(1,2));
assert(sol.spatial_converged==1 && history(end,6)<history(2,6));
display("Observed order from three uniformly refined meshes",history(end,8));
display("Cells, unknowns and mean",history(:,2:4));
display("Spatial stopping reason",sol.spatial_status);

% With a=x/gap, the analytical potential is 10*(1-a)+8*a*(1-a).
% Its volume mean is 5+8/6 V. Include the distributed charge in the balance.
matrix a=sol.points(:,1)/gap;
matrix exact=10*(1-a)+8*a.*(1-a);
matrix deviation=max(abs(sol.values-exact));
real charge=sol.measure*density;
assert(abs(mpaverage(sol)-19/3)<0.05 && deviation(1)<0.15);
assert(abs(mpbalance(sol))<charge*1e-6);
assert(abs(sol.integral/charge-1)<1e-8);
display("Mean potential (V) and charge (pC)",mpaverage(sol),1e12*charge);
display("Maximum nodal discrepancy (V)",deviation(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=-156,elevation=26));
title("Potential in the dielectric (V)");
subplot(1,2,2);
mpplot(sol,options(quantity="convergence"));
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Elements");
ylabel("Mean potential (V)");
title("Uniform refinement");
