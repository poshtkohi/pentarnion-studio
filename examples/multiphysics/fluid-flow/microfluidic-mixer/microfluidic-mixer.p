% Model geometry is in micrometres. Boundary formulas and probes use
% metres. At y=200 micrometres the peak axial speed is 1 mm/s.
record grid=cadmesh(cadrectangle(0,0,1000,400),29);
record m=mpcomponent(mpmodel("Two streams"),"channel",grid,
    options(length_unit="um",thickness=100,thickness_unit="um"));
m=mpselect(m,"fluid","region");
m=mpselect(m,"inlet","boundary",options(box=[0,0,0,0,400,0]));
m=mpselect(m,"outlet","boundary",options(box=[1000,0,0,1000,400,0]));
m=mpmaterial(m,"liquid","fluid",options(density=1000,dynamic_viscosity=0.001));
m=mpphysics(m,"creeping_flow","flow");
m=mpboundary(m,"flow","inlet","velocity",options(x="25000*y*(0.0004-y)",y="0"));
m=mpboundary(m,"flow","outlet","velocity",options(x="25000*y*(0.0004-y)",y="0"));

% Use the same velocity and smoothly varying inlet for two solutes.
function record mix(record model,real diffusion) {
    record a=mpphysics(model,"transport_diluted_species","c",options(diffusivity=diffusion,initial=0.5));
    a=mpboundary(a,"c","inlet","inlet",options(value="0.5+0.5*tanh((y-0.0002)/0.00003)"));
    a=mpboundary(a,"c","outlet","outlet");
    a=mpcoupling(a,"fluid_transport","flow","c");
    record result=mpsolve(mpstudy(a,"flow,c",options(tolerance=1e-11)));
    return mpresult(result,"c");
}
record slow=mix(m,1e-9);
record fast=mix(m,1e-8);
matrix y=reshape(linspace(0,400,51),51,1);
matrix pts=[0.001*ones(51,1),1e-6*y];
matrix a1=reshape(mpprobe(slow,pts),51,1);
matrix a2=reshape(mpprobe(fast,pts),51,1);
real c1=abs(a1(end)-a1(1));
real c2=abs(a2(end)-a2(1));
assert(c2<c1 && c1>0.1);
assert(abs(fast.balance)<1e-5*abs(fast.inflow) && fast.outflow>0);
display("Outlet concentration contrast (mol/m^3), slow and fast",c1,c2);
display("Tracer inflow, outflow and imbalance (mol/s)",fast.inflow,fast.outflow,fast.balance);

figure(1);
clf();
subplot(1,2,1);
mpplot(fast);
plotstyle(options(context_visible=false,legend_visible=false,
    color_map=[0.16,0.17,0.40;0.11,0.35,0.55;0.09,0.56,0.59;0.32,0.75,0.50;0.79,0.88,0.39;1.00,0.92,0.53],color_limits=[0,1]));
xlabel("x (m)");
ylabel("y (m)");
title("Fast tracer (mol/m^3)");
subplot(1,2,2);
plot(y,a1);
hold("on");
plot(y,a2);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
% D is the diffusion coefficient in square metres per second.
legend("D = 1e-9","D = 1e-8",options(position=[0.76,0.24],columns=1,font_size=10));
xlabel("Height (micrometres)");
ylabel("Tracer (mol/m^3)");
title("Outlet mixing");
