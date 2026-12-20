% A flexible upper wall bows into a rectangular channel.
% The imposed displacement vanishes at both corners.
record grid=cadmesh(cadrectangle(0,0,2,1),0.24);
record m=mpcomponent(mpmodel("Flexible wall"),"channel",grid);
m=mpselect(m,"roof","boundary",options(box=[0,1,0,2,1,0]));
record sol=mpmotion(m,options(times=[0,0.5,1],boundary="roof",
    x="0",y="-0.12*t*x*(2-x)",smoothing="elastic",
    poisson=0.3,remesh_quality=0.95));

% The integral of x*(2-x) between 0 and 2 is 4/3.
% The high quality threshold deliberately requests local refinement.
record first=mpframe(sol,1);
assert(sol.min_jacobian>0 && sol.min_quality>0 && sol.remeshes>0);
assert(abs(sol.measure-1.84)<1e-6 && sol.gcl_error<1e-8);
display("Remeshes, final volume (m^3)",sol.remeshes,sol.measure);
display("Minimum local Jacobian and element quality",sol.min_jacobian,sol.min_quality);

figure(1);
clf();
subplot(1,2,1);
mpplot(first,options(quantity="quality",show_mesh=true));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false,color_limits=[0,1]));
title("Initial element quality");
subplot(1,2,2);
mpplot(sol,options(quantity="quality",show_mesh=true));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false,color_limits=[0,1]));
title("Final element quality");
