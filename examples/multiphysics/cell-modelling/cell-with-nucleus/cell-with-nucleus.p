% A passive tracer crosses a nuclear envelope through a local gate.
% Use a scaled geometry. The rates illustrate coupling, not measured biology.
record shape=cadfragment(cadsphere(0,0,0,1),cadsphere(-0.18,0,0,0.45));
record grid=cadmesh(shape,0.23);
% Find the smaller of two nested regions from their x extents.
% CAD group tags may change when the mesh is regenerated.
matrix regions=cadgroups(grid,"region");
assert(size(regions,1)==2 && grid.interface_count>0 && grid.min_quality>0);
real core_tag=regions(1,1);
real shell_tag=regions(2,1);
if (regions(1,6)>regions(2,6)) {
    core_tag=regions(2,1);
    shell_tag=regions(1,1);
}

record m=mpcomponent(mpmodel("Envelope transport"),"cell",grid);
m=mpselect(m,"cytoplasm","region",options(tags=shell_tag));
m=mpselect(m,"nucleus","region",options(tags=core_tag));
m=mpselect(m,"envelope","interface");
m=mpmaterial(m,"cytosol","cytoplasm");
m=mpmaterial(m,"interior","nucleus");
m=mpfield(m,"u","equation",options(selection="cytoplasm",unit="mol/m^3",
    source_unit="mol/(m^3*s)",initial="1+0.5*x",capacity=1,capacity_unit="1"));
m=mpequation(m,"u",options(diffusion="0.2"));
m=mpfield(m,"v","equation",options(selection="nucleus",unit="mol/m^3",
    source_unit="mol/(m^3*s)",initial=0,capacity=1,capacity_unit="1"));
m=mpequation(m,"v",options(diffusion="0.12"));

% g is a dimensionless state on each point of the envelope.
% Both adjacent volume concentrations affect its opening rate.
m=mpfield(m,"g","equation",options(location="interface",selection="envelope",
    unit="1",source_unit="1/s",capacity=1,capacity_unit="1",initial=0.2));
m=mpkinetics(m,"g","0.5*(u+v)*(1-g)-0.1*g");
m=mptransfer(m,"envelope","u","v","0.3*g*(u-v)","mol/(m^2*s)");
record sol=mpsolve(mpstudy(m,"u,v,g",options(type="transient",domains=1,method="bdf2",
    end_time=1,step=0.1,save_every=1,tolerance=1e-9,absolute_tolerance=1e-11)));
record nucleus=mpresult(sol,"v");
record gate=mpresult(sol,"g");

% The dimensionless gate stores no tracer. Add the two amounts in moles
% and compare with the initial integral on this particular mesh.
matrix total=sol.stored+nucleus.stored;
matrix drift=max(abs(total-total(1)));
matrix low=min(min(gate.samples));
matrix high=max(max(gate.samples));
matrix min_final=min(gate.values);
matrix max_final=max(gate.values);
assert(drift(1)<1e-7 && low(1)>0 && high(1)<1);
assert(max_final(1)>min_final(1)+0.001 && mpaverage(gate)>0.2);
assert(mpaverage(nucleus)>0 && mpaverage(nucleus)<mpaverage(sol));
display("Surface-averaged open fraction",mpaverage(gate));
display("Nuclear and cytoplasmic means (mol/m^3)",mpaverage(nucleus),mpaverage(sol));
display("Maximum tracer drift (mol)",drift(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(gate);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=-78,elevation=25));
title("Open fraction at 1 s");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
plot(sol.times,sol.stored/sol.measure);
hold("on");
plot(sol.times,nucleus.stored/nucleus.measure);
hold("off");
legend("Cytoplasm","Nucleus",options(position=[0.29,0.59],columns=1,font_size=10));
xlabel("Time (s)");
ylabel("Mean concentration (mol/m^3)");
title("Uptake by the nucleus");
