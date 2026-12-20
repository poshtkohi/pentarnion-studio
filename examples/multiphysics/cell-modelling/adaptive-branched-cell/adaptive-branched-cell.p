% A scaled cell body with a bifurcating process and a western extension.
% Each tapered segment starts inside its parent. A rotation maps the
% positive z axis onto the segment direction.
function record process_segment(matrix a, matrix b, real r0, real r1) {
    real dx=b(1)-a(1);
    real dy=b(2)-a(2);
    real dz=b(3)-a(3);
    real distance=sqrt(dx*dx+dy*dy+dz*dz);
    record taper=cadcone(0,0,0,r0,r1,distance);
    record oriented=cadrotate(taper,0,0,0,-dy,dx,0,acos(dz/distance));
    return cadtranslate(oriented,a(1),a(2),a(3));
}
record soma=cadsphere(0,0,0,1.4);
record trunk=cadunion(soma,process_segment([0.8,0,0],[3,0,0],0.5,0.4));
record upper=cadunion(trunk,process_segment([2.65,0,0],[4,1.6,0.4],0.32,0.22));
record lower=cadunion(upper,process_segment([2.65,0,0],[4.4,-1.4,-0.3],0.32,0.22));
record body=cadunion(lower,process_segment([-0.8,0,0],[-3.4,-0.9,0.2],0.5,0.28));
record grid=cadmesh(body,0.53);
assert(body.solids==1 && grid.min_quality>0);

% A step-like profile relaxes by diffusion inside the sealed volume.
record m=mpcomponent(mpmodel("Branched cell"),"cell",grid);
m=mpselect(m,"fluid","region");
m=mpmaterial(m,"cytoplasm","fluid");
m=mpphysics(m,"transport_diluted_species","u",options(diffusivity=0.8,
    initial="1-0.7*tanh(2*x)"));
record study=mpstudy(m,"u",options(type="transient",method="bdf",end_time=1,
    output_times=linspace(0,1,21),rtol=1e-6,atol=1e-8));
record sol=mpsolve(study,options(spatial_adaptive=true,max_refinements=2,
    spatial_rtol=1e-5,max_elements=20000,indicator="recovery",
    field="u",quantity="maximum"));
matrix history=sol.spatial_history;
assert(sol.spatial_levels>=2 && history(end,2)>history(1,2));
display("Cells, unknowns and maximum",history(:,2:4));
display("Spatial stopping reason",sol.spatial_status);

% Equal probe distances make the effect of the asymmetric shape visible.
matrix probes=mpprobe(sol,[-0.8,0,0;0,0,0;0.8,0,0]);
matrix drift=max(abs(sol.stored/sol.stored(1)-1));
assert(drift(1)<1e-6 && abs(sol.measure-grid.measure)<1e-8);
assert(probes(end,1)<probes(1,1) && probes(end,3)>probes(1,3));
assert(probes(end,1)>probes(end,2) && probes(end,2)>probes(end,3));
display("Final concentrations (mol/m^3)",probes(end,:));
display("Maximum relative inventory change",drift(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=160,elevation=45));
title("Tracer at 1 s (mol/m^3)");
subplot(1,2,2);
plot(sol.times,probes(:,1));
hold("on");
plot(sol.times,probes(:,2));
plot(sol.times,probes(:,3));
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("West","Centre","East",options(location="northeast",columns=3,font_size=9));
xlabel("Time (s)");
ylabel("Concentration (mol/m^3)");
title("Three probes in the cell body");
