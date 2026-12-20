% A scaled 3D cell has two slowly exchanging compartments. A short
% opening transient on the nuclear envelope sets the local permeability.
record geometry=cadfragment(cadsphere(0,0,0,1),cadsphere(-0.12,0,0,0.47));
record grid=cadmesh(geometry,0.43);
matrix regions=cadgroups(grid,"region");
assert(size(regions,1)==2 && grid.interface_count>0 && grid.min_quality>0);
real core=regions(1,1);
real shell=regions(2,1);
if (regions(1,6)>regions(2,6)) {
    core=regions(2,1);
    shell=regions(1,1);
}
record m=mpcomponent(mpmodel("Fast gates and slow uptake"),"cell",grid);
m=mpselect(m,"nucleus","region",options(tags=core));
m=mpselect(m,"cytoplasm","region",options(tags=shell));
m=mpselect(m,"envelope","interface");
m=mpmaterial(m,"inner","nucleus");
m=mpmaterial(m,"outer","cytoplasm");
m=mpphysics(m,"transport_diluted_species","u",options(selection="cytoplasm",
    initial="1+0.35*x",diffusivity=0.05));
m=mpphysics(m,"transport_diluted_species","v",options(selection="nucleus",
    initial=0,diffusivity=0.04));
m=mpphysics(m,"membrane_transport","g",options(selection="envelope",
    unit="1",source_unit="1/s",initial=0));

% Relax to an uneven opening profile in 10 ms. The two volume
% equations see the same gate-controlled flux with opposite signs.
m=mpkinetics(m,"g","100*(0.5+0.4*x-g)");
m=mptransfer(m,"envelope","u","v","0.04*g*(u-v)","mol/(m^2*s)");
matrix times=[0,0.002,0.005,0.01,0.02,0.05,0.1,0.2,0.4,0.6,0.8,1,1.5,2,3,4];
record cyt=mpsolve(mpstudy(m,"u,v,g",options(type="transient",method="bdf",
    end_time=4,max_step=0.5,initial_step=1e-5,rtol=1e-5,
    atol=[1e-7,1e-7,1e-8],output_times=times)));
record nucleus=mpresult(cyt,"v");
record gate=mpresult(cyt,"g");

% The gate has an independent exact solution at each surface vertex.
% Use the actual mesh volume when checking conservation of the tracer.
matrix expected=(0.5+0.4*gate.points(:,1))*(1-exp(-100*times));
matrix gate_error=max(max(abs(gate.samples-expected)));
matrix total=cyt.stored+nucleus.stored;
matrix drift=max(abs(total-total(1)))/total(1);
matrix imbalance=max(abs(cyt.exchange+nucleus.exchange));
assert(gate_error(1)<0.0002 && drift(1)<1e-5 && imbalance(1)<1e-8);
assert(mpaverage(nucleus)>0.1 && mpaverage(nucleus)<mpaverage(cyt));
display("Accepted and rejected steps",cyt.steps,cyt.rejected_steps);
display("Maximum gate error and relative amount drift",gate_error(1),drift(1));
display("Final nuclear concentration (mol/m^3)",mpaverage(nucleus));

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
plotstyle(options(context_visible=false,line_width=2));
plot(cyt.times,cyt.stored/cyt.measure);
hold("on");
plot(cyt.times,nucleus.stored/nucleus.measure);
hold("off");
legend("Cytoplasm","Nucleus",options(position=[0.4,0.56],columns=1,font_size=10));
xlabel("Time (s)");
ylabel("Mean concentration (mol/m^3)");
title("Exchange across the envelope");
