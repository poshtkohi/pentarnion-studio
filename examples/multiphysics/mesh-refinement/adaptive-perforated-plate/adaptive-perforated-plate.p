% A square plate loses heat through both the outer edge and a circular bore.
% The polygonal approximation to the circle stays fixed during refinement.
record shape=caddifference(cadrectangle(0,0,1,1),caddisk(0.42,0.5,0.18));
record grid=cadmesh(shape,0.15);
record m=mpcomponent(mpmodel("Cooled plate"),"plate",grid,options(thickness=0.02,thickness_unit="m"));
m=mpselect(m,"body","region");
m=mpselect(m,"edges","boundary");
m=mpmaterial(m,"metal","body");
m=mpphysics(m,"heat_transfer","T",options(conductivity=5,source=1000,initial=300));
m=mpboundary(m,"T","edges","fixed",options(value=300,unit="K"));
record study=mpstudy(m,"T",options(tolerance=1e-10));

% Refine where the heat flux changes across an element edge.
record sol=mpsolve(study,options(spatial_adaptive=true,max_refinements=4,
    spatial_rtol=1e-6,max_elements=8000,indicator="jump",
    field="T",quantity="maximum"));
matrix history=sol.spatial_history;
assert(sol.spatial_levels>=2 && history(end,2)>history(1,2));
display("Cells, unknowns and maximum",history(:,2:4));
display("Spatial stopping reason",sol.spatial_status);

% The reactions must remove the generated heat on the actual meshed volume.
matrix removed=-sum(sol.reactions);
matrix peak=max(sol.values);
assert(abs(sol.measure-grid.measure*0.02)<1e-10);
assert(abs(removed(1)-1000*sol.measure)<1e-7 && abs(mpbalance(sol))<1e-7);
assert(peak(1)>300 && abs(peak(1)-history(end,4))<1e-9);
display("Heat removed (W)",removed(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol);
axis([0,1,0,1]);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Plate temperature (K)");
subplot(1,2,2);
mpplot(sol,options(quantity="convergence"));
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Elements");
ylabel("Temperature (K)");
title("Hottest point under refinement");
