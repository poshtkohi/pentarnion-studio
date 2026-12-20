% A thin plate occupies [0,2] by [0,1]. A circular cut-out removes area pi*r^2.
real radius=0.2;
record plate=cadrectangle(0,0,2,1);
record bore=caddisk(1,0.5,radius);
record section=caddifference(plate,bore);
assert(abs(section.area-(2-acos(-1)*radius^2))<1e-8);

% Straight triangles approximate the circular wall. Refine just around the hole.
record planar=cadmesh(section,0.15,
    options(refine_box=[0.7,0.2,-0.1,1.3,0.8,0.1,0.05]));
assert(planar.dimension==2 && size(planar.cells,2)==3);
assert(abs(planar.measure-section.area)<0.015 && planar.min_quality>0);
display("CAD area, mesh area",section.area,planar.measure);

% Supply the tagged boundary edges to the 2D elliptic finite element solver.
% The plate has unit conductivity and a unit heat source. All edges are held at zero.
native function real heat_source(real x,real y) {
    return 1.0;
}
record domain=trimesh(planar.vertices,planar.cells,options(boundary_tags=planar.boundary));
record temperature=femsolve(domain,@heat_source,options(order=1));
assert(temperature.converged==1 && norm(temperature.dof_values)>0);
display("Temperature degrees of freedom",temperature.dofs);

figure(1);
clf();
subplot(1,2,1);
cadplot(planar);
title("Refined triangular mesh");
subplot(1,2,2);
femplot(temperature);
title("Steady temperature");
