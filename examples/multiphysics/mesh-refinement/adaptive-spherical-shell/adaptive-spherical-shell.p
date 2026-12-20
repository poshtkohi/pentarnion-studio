% Harmonic temperature on a spherical shell of inner radius 0.5 m.
% P1 refinement keeps the original flat faces. Prescribe the analytical
% temperature at the actual boundary nodes, including new edge midpoints.
record shell=caddifference(cadsphere(0,0,0,1),cadsphere(0,0,0,0.5));
record grid=cadmesh(shell,0.27);
record m=mpcomponent(mpmodel("Harmonic shell"),"shell",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"faces","boundary");
m=mpmaterial(m,"solid","body");
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,initial=300));
m=mpboundary(m,"T","faces","fixed",options(value="260+40/sqrt(x*x+y*y+z*z)",unit="K"));
record study=mpstudy(m,"T",options(tolerance=1e-10));
record sol=mpsolve(study,options(spatial_adaptive=true,max_refinements=2,
    spatial_rtol=1e-7,max_elements=35000,indicator="recovery",
    field="T",quantity="mean"));
matrix history=sol.spatial_history;
assert(sol.spatial_levels>=2 && history(end,2)>history(1,2));
display("Cells, unknowns and mean",history(:,2:4));
display("Spatial stopping reason",sol.spatial_status);

% Evaluate the radial solution at nodes and off the mesh nodes.
matrix p=sol.points;
matrix r=sqrt(p(:,1).*p(:,1)+p(:,2).*p(:,2)+p(:,3).*p(:,3));
matrix nodal=max(abs(sol.values-(260+40*(r.^(-1)))));
matrix radii=reshape(linspace(0.52,0.92,41),41,1);
matrix numerical=reshape(mpprobe(sol,[zeros(41,1),zeros(41,1),radii]),41,1);
matrix exact=260+40*(radii.^(-1));
matrix worst=max(abs(numerical-exact));
assert(abs(sol.measure-grid.measure)<1e-8 && abs(mpbalance(sol))<1e-6);
assert(worst(1)<12 && nodal(1)<12);
display("Maximum nodal and radial errors (K)",nodal(1),worst(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="spatial_error"));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=-45,elevation=20));
title("Outer-face indicator");
subplot(1,2,2);
plot(radii,exact);
hold("on");
plot(radii,numerical);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Analytical","Computed",options(location="northeast",columns=1,font_size=10));
xlabel("Radius (m)");
ylabel("Temperature (K)");
title("Along the positive z axis");
