% Cut out the upper right quarter of a square. The two inner walls meet
% at the origin, forming a re-entrant corner with interior angle 270 degrees.
record shape=caddifference(cadrectangle(-1,-1,2,2),cadrectangle(0,0,1,1));
record grid=cadmesh(shape,0.24);
record m=mpcomponent(mpmodel("Interior corner"),"plate",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"edges","boundary");
m=mpmaterial(m,"solid","body");
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,source=1));
m=mpboundary(m,"T","edges","fixed",options(value=0,unit="K"));

% Stop once the mean rise changes by at most 1% and the relative change
% across the field is at most 1.5%. The corner gradient is singular.
record study=mpstudy(m,"T");
record sol=mpsolve(study,options(spatial_adaptive=true,max_refinements=4,
    spatial_rtol=0.01,field_rtol=0.015,max_elements=8000,indicator="recovery",
    field="T",quantity="mean"));
matrix history=sol.spatial_history;
assert(sol.spatial_levels>=2 && history(end,2)>history(1,2));
assert(sol.spatial_converged==1 && history(end,6)<=0.01 && history(end,7)<=0.015);
display("Cells, unknowns and mean",history(:,2:4));
display("Spatial stopping reason",sol.spatial_status);

% On nested P1 spaces with unit source the mean grows towards its limit.
matrix positive=max(sol.indicators);
assert(abs(sol.measure-3)<1e-10 && abs(sol.integral-3)<1e-8);
assert(abs(mpbalance(sol))<1e-7 && positive(1)>0);
assert(history(end,4)>history(1,4) && abs(mpaverage(sol)-history(end,4))<1e-9);
display("Final mean rise (K)",mpaverage(sol));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="spatial_error"));
axis([-1,1,-1,1]);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Gradient recovery indicator");
subplot(1,2,2);
mpplot(sol,options(quantity="convergence"));
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Elements");
ylabel("Mean rise (K)");
title("Mean rise under refinement");
