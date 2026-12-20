% A coated sphere takes up material from a nonuniform reservoir.
% The outer concentration ramps from zero, strongest at its north pole.
record shape=cadfragment(cadsphere(0,0,0,1),cadsphere(0,0,0,0.5));
record grid=cadmesh(shape,0.23);
% Find the smaller of two concentric regions from their x extents.
% CAD group tags may change when the mesh is regenerated.
matrix regions=cadgroups(grid,"region");
assert(size(regions,1)==2 && grid.interface_count>0 && grid.min_quality>0);
real core_tag=regions(1,1);
real shell_tag=regions(2,1);
if (regions(1,6)>regions(2,6)) {
    core_tag=regions(2,1);
    shell_tag=regions(1,1);
}

record m=mpcomponent(mpmodel("Core-shell uptake"),"particle",grid);
m=mpselect(m,"core","region",options(tags=core_tag));
m=mpselect(m,"coat","region",options(tags=shell_tag));
m=mpselect(m,"joint","interface");
m=mpselect(m,"outside","boundary");
m=mpmaterial(m,"grain","core");
m=mpmaterial(m,"porous","coat");
m=mpfield(m,"u","equation",options(selection="core",unit="mol/m^3",
    source_unit="mol/(m^3*s)",initial=0,capacity=1,capacity_unit="1"));
m=mpequation(m,"u",options(diffusion="0.12"));
m=mpfield(m,"v","equation",options(selection="coat",unit="mol/m^3",
    source_unit="mol/(m^3*s)",initial=0,capacity=1,capacity_unit="1"));
m=mpequation(m,"v",options(diffusion="0.35"));
m=mptransfer(m,"joint","v","u","0.4*(v-u)","mol/(m^2*s)");

% Position z is in metres. Time t is the current implicit step in seconds.
m=mpboundary(m,"v","outside","fixed",options(
    value="(1+0.5*z)*(1-exp(-3*t))",unit="mol/m^3"));
record sol=mpsolve(mpstudy(m,"u,v",options(type="transient",domains=1,method="bdf2",
    end_time=1,step=0.1,save_every=1,tolerance=1e-9,absolute_tolerance=1e-11)));
record coating=mpresult(sol,"v");

% Recover both pole values at every saved time and compare the entire
% prescribed history. Uptake is slower in the core than in the coating.
matrix north=mpprobe(coating,[0,0,1]);
matrix south=mpprobe(coating,[0,0,-1]);
matrix ramp=1-exp(-3*sol.times);
matrix pole_error=max(abs(north-1.5*ramp)+abs(south-0.5*ramp));
matrix near_top=mpprobe(sol,[0,0,0.35]);
matrix near_bottom=mpprobe(sol,[0,0,-0.35]);
integer frames=size(sol.times,1);
assert(pole_error(1)<1e-8 && near_top(frames)>near_bottom(frames));
assert(mpaverage(coating)>mpaverage(sol) && mpaverage(sol)>0);
matrix mismatch=max(abs(sol.exchange+coating.exchange));
matrix defect=max(abs(sol.balance_history)+abs(coating.balance_history));
assert(mismatch(1)<1e-8 && defect(1)<1e-7);
display("Final core and coating means (mol/m^3)",mpaverage(sol),mpaverage(coating));
display("Maximum boundary error (mol/m^3)",pole_error(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=-45,elevation=20));
title("Core at 1 s (mol/m^3)");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
plot(sol.times,near_top);
hold("on");
plot(sol.times,near_bottom);
hold("off");
legend("Upper probe","Lower probe",options(location="northwest",columns=1,font_size=10));
xlabel("Time (s)");
ylabel("Concentration (mol/m^3)");
title("Two probes inside the core");
