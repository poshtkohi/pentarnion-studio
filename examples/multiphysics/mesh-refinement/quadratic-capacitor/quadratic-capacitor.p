% A dielectric with uniform space charge lies between two 2 mm plates.
% A P2 field can reproduce this potential on the original straight tetrahedra.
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
record study=mpstudy(m,"phi",options(order=2,tolerance=1e-10,absolute_tolerance=1e-21));
record sol=mpsolve(study);

% Check all DOFs against the exact quadratic potential in SI coordinates.
matrix a=sol.points(:,1)/gap;
matrix exact=10*(1-a)+8*a.*(1-a);
matrix err=max(abs(sol.values-exact));
real charge=density*sol.measure;
assert(sol.order==2 && size(sol.points,1)>grid.node_count);
assert(err(1)<1e-6 && abs(mpaverage(sol)-19/3)<1e-7);
assert(abs(mpbalance(sol))<1e-6*charge);

% At x=0 and x=L the electric field is 2/L and 18/L, respectively.
% The dielectric's outward direction is negative x on the left plate.
real left_flux=mpflux(sol,"left");
real right_flux=mpflux(sol,"right");
assert(abs(left_flux/charge+1/8)<1e-6 && abs(right_flux/charge-9/8)<1e-6);
display("Outward displacement fluxes as fractions of total charge",left_flux/charge,right_flux/charge);
display("Tetrahedra, unknowns, mean (V)",grid.cell_count,sol.dofs,mpaverage(sol));
display("Maximum discrepancy (V)",err(1));

% On the centreline, plot the voltage added by the space charge.
matrix s=linspace(0.01,0.99,41);
matrix p=[gap*reshape(s,41,1),0.001*ones(41,2)];
matrix drop=mpprobe(sol,p)-10*(1-s);
assert(norm(drop-8*s.*(1-s))<1e-5);
figure(1);
clf();
subplot(1,2,1);
mpplot(sol);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=-156,elevation=24));
title("Potential in the gap (V)");
subplot(1,2,2);
plot(1000*gap*s,drop);
plotstyle(options(context_visible=false,line_width=2,legend_visible=false));
xlabel("Distance (mm)");
ylabel("Potential increment (V)");
title("Effect of the space charge");
