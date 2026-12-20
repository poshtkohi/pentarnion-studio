% Resolve fields on both sides of a curved nuclear envelope.
% The numbers define a scaled transport benchmark.
record cell_body=cadsphere(0,0,0,1);
record core=cadsphere(-0.12,0,0,0.47);
record grid=cadmesh(cadfragment(cell_body,core),0.39,options(geometry_order=2));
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

% Keep the step fixed to compare the gate with its discrete recurrence.
% All three fields use P2 so the gate can exactly represent affine x
% on a quadratic map, including its edge nodes.
real dt=0.1;
record study=mpstudy(m,"u,v,g",options(type="transient",method="backward_euler",
    order=2,step=dt,end_time=0.5,tolerance=1e-8));
record cyt=mpsolve(study);
record nuc=mpresult(cyt,"v");
record gate=mpresult(cyt,"g");

% Check all saved inventories and the final gate profile on the curved wall.
matrix total=cyt.stored+nuc.stored;
matrix drift=max(abs(total/total(1)-1));
matrix mismatch=max(abs(cyt.exchange+nuc.exchange));
matrix gate_error=max(abs(gate.values-(0.5+0.4*gate.points(:,1))*(1-(1+8*dt)^(-5))));
assert(drift(1)<1e-6 && mismatch(1)<1e-7 && gate_error(1)<1e-4);
assert(mpaverage(nuc)>0 && mpaverage(nuc)<mpaverage(cyt));
assert(abs((cyt.measure+nuc.measure)/cell_body.volume-1)<0.02);
display("Maximum gate error",gate_error(1));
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
