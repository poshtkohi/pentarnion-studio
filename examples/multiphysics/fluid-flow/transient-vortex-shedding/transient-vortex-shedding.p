% Startup at a nominal Re=100. The axial flow ramps up from rest.
% A brief transverse inlet pulse seeds asymmetry in this short channel.
% Keep the output times, number of samples and movie frame limit consistent.
boolean export_mp4=false;
record duct=cadrectangle(0,0,1.2,0.41);
record section=caddifference(duct,caddisk(0.2,0.2,0.05));
record grid=cadmesh(section,0.09,options(geometry_order=2,
    refine_box=[0.12,0.10,-0.1,0.70,0.33,0.1,0.027]));
record m=mpcomponent(mpmodel("Cylinder wake"),"channel",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"inlet","boundary",options(box=[0,0,0,0,0.41,0]));
m=mpselect(m,"outlet","boundary",options(box=[1.2,0,0,1.2,0.41,0]));
m=mpselect(m,"post","boundary",options(box=[0.14,0.14,0,0.26,0.26,0]));
m=mpmaterial(m,"liquid","fluid",options(density=1,dynamic_viscosity=0.001));
m=mpphysics(m,"laminar_flow","flow");
m=mpboundary(m,"flow","post","no_slip");
m=mpboundary(m,"flow","outlet","pressure",options(value=0));
m=mpboundary(m,"flow","inlet","velocity",options(
    x="6*y*(0.41-y)*(1-exp(-30*t))/(0.41*0.41)",
    y="0.6*y*(0.41-y)*sin(19*t)*exp(-4*t)/(0.41*0.41)"));
matrix times=linspace(0,1.2,21);
record sol=mpsolve(mpstudy(m,"flow",options(type="transient",times=times,
    scheme="bdf2",step=0.02,method="newton",tolerance=1e-7)));

% Use a symmetric diverging scale so that zero vorticity is nearly white.
matrix colours=[0.05,0.25,0.55;0.10,0.53,0.72;0.63,0.80,0.88;0.96,0.97,0.96;
    0.99,0.79,0.61;0.87,0.41,0.21;0.62,0.11,0.12];

% Sample the wake at the requested times. Keep a single colour range
% throughout the optional movie so that neighbouring frames compare.
integer saved_count=numel(times);
matrix wake=zeros(saved_count,1);
for (idx=1:saved_count) {
    record sample=mpframe(sol,idx);
    matrix u=mpprobe(sample,[0.50,0.2]);
    wake(idx)=u(2);
}
% Follow a fluid particle from near the inlet through the saved frames.
record path_history=mppathline(sol,[0.04,0.10],options(step=0.01,max_steps=160));
assert(size(path_history.points,1)>10 && path_history.points(end,1)>0.2);
display("Last particle time (s) and location (m)",path_history.times(end),path_history.points(end,:));

if (export_mp4 && uicapabilities().mp4) {
    figure(8);
    clf();
    record clip=moviecreate(8,options(fps=10,max_frames=saved_count));
    for (idx=1:saved_count) {
        mpplot(mpframe(sol,idx),options(quantity="vorticity"));
        axis("equal");
        plotstyle(options(context_visible=false,legend_visible=false,color_map=colours,color_limits=[-35,35]));
        title("Cylinder wake, vorticity (1/s)");
        xlabel("x (m)");
        ylabel("y (m)");
        moviecapture(clip);
    }
    record saved=movieexport(clip,"cylinder-wake.mp4",
        options(format="mp4",width=760,height=350,fps=10,overwrite=1));
    display("Saved",saved.path);
    movieclose(clip);
}
matrix low=min(wake);
matrix high=max(wake);
assert(sol.converged==1 && numel(sol.times)==saved_count && high(1)>0.02 && low(1)<-0.02);
display("Transverse velocity range at the wake probe (m/s)",low(1),high(1));
display("Final outlet flow (m^3/s)",mpflowrate(sol,"outlet"));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="vorticity"));
axis("equal");
xlim([0.04,0.68]);
ylim([0,0.41]);
plotstyle(options(context_visible=false,legend_visible=false,
    color_map=colours,color_limits=[-35,35]));
xlabel("x (m)");
ylabel("y (m)");
title("Final vorticity (1/s)");
subplot(1,2,2);
plot(times,wake);
plotstyle(options(context_visible=false,line_width=2,legend_visible=false));
xlabel("Time (s)");
ylabel("y-velocity (m/s)");
title("Wake at x = 0.5 m");
