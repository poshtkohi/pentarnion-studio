% Refine a three-dimensional cell with a gated internal envelope.
% The numbers define a scaled transport benchmark.
record cell_body=cadsphere(0,0,0,1);
record core=cadsphere(-0.12,0,0,0.47);
record grid=cadmesh(cadfragment(cell_body,core),0.43);
matrix regions=cadgroups(grid,"region");
assert(size(regions,1)==2 && grid.interface_count>0);
real core_tag=regions(1,1);
real shell_tag=regions(2,1);
if (regions(1,6)>regions(2,6)) {
    core_tag=regions(2,1);
    shell_tag=regions(1,1);
}

record m=mpcomponent(mpmodel("Gated envelope"),"cell",grid);
m=mpselect(m,"nucleus","region",options(tags=core_tag));
m=mpselect(m,"cytoplasm","region",options(tags=shell_tag));
m=mpselect(m,"wall","interface");
m=mpmaterial(m,"inner","nucleus");
m=mpmaterial(m,"outer","cytoplasm");
m=mpphysics(m,"transport_diluted_species","u",options(selection="cytoplasm",
    diffusivity=0.05,initial="1+0.35*x"));
m=mpphysics(m,"transport_diluted_species","v",options(selection="nucleus",
    diffusivity=0.04,initial=0));
m=mpphysics(m,"membrane_transport","g",options(selection="wall",
    unit="1",source_unit="1/s",initial=0));
m=mpkinetics(m,"g","8*(0.5+0.4*x-g)");
m=mptransfer(m,"wall","u","v","0.08*g*(u-v)","mol/(m^2*s)");
record study=mpstudy(m,"u,v,g",options(type="transient",method="bdf",end_time=1,
    output_times=linspace(0,1,21),rtol=1e-6,atol=[1e-8,1e-8,1e-9]));
record cyt=mpsolve(study,options(spatial_adaptive=true,max_refinements=2,
    spatial_rtol=1e-4,max_elements=10000,indicator="combined",
    field="v",quantity="mean"));
matrix history=cyt.spatial_history;
assert(cyt.spatial_levels>=2 && history(end,2)>history(1,2));
display("Cells, unknowns and mean",history(:,2:4));
display("Spatial stopping reason",cyt.spatial_status);
record nuc=mpresult(cyt,"v");
record gate=mpresult(cyt,"g");

% Check all saved inventories and the final gate profile on the refined wall.
matrix total=cyt.stored+nuc.stored;
matrix drift=max(abs(total/total(1)-1));
matrix mismatch=max(abs(cyt.exchange+nuc.exchange));
matrix gate_error=max(abs(gate.values-(0.5+0.4*gate.points(:,1))*(1-exp(-8))));
assert(drift(1)<1e-6 && mismatch(1)<1e-7 && gate_error(1)<1e-4);
assert(mpaverage(nuc)>0 && mpaverage(nuc)<mpaverage(cyt));
assert(abs(cyt.measure+nuc.measure-grid.measure)<1e-9);
display("Nuclear concentration (mol/m^3) and inventory drift",mpaverage(nuc),drift(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(gate);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=-70,elevation=24));
title("Open fraction on the envelope");
subplot(1,2,2);
plot(cyt.times,cyt.stored/cyt.measure);
hold("on");
plot(nuc.times,nuc.stored/nuc.measure);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Cytoplasm","Nucleus",options(position=[0.4,0.56],columns=1,font_size=10));
xlabel("Time (s)");
ylabel("Mean concentration (mol/m^3)");
title("Transfer across the envelope");
