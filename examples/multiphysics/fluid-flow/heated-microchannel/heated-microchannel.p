% Water in a 1 mm long duct. Fluid enters at 300 K and the lower
% wall exchanges heat with a 320 K reservoir. Lengths in formulas
% and probe points use SI even though the mesh uses micrometres.
record grid=cadmesh(cadrectangle(0,0,1000,400),29);
record m=mpcomponent(mpmodel("Heated microchannel"),"channel",grid,
    options(length_unit="um",thickness=100,thickness_unit="um"));
m=mpselect(m,"fluid","region");
m=mpselect(m,"inlet","boundary",options(box=[0,0,0,0,400,0]));
m=mpselect(m,"outlet","boundary",options(box=[1000,0,0,1000,400,0]));
m=mpmaterial(m,"liquid","fluid",options(density=1000,dynamic_viscosity=0.001));
m=mpselect(m,"heater","boundary",options(box=[0,0,0,1000,0,0]));
m=mpphysics(m,"creeping_flow","flow");

function record heated(record model,string profile) {
    record a=mpboundary(model,"flow","inlet","velocity",options(x=profile,y="0"));
    a=mpboundary(a,"flow","outlet","velocity",options(x=profile,y="0"));
    a=mpphysics(a,"heat_transfer","T",options(conductivity=0.6,capacity=4.18e6,initial=300));
    a=mpboundary(a,"T","inlet","inlet",options(value=300));
    a=mpboundary(a,"T","heater","robin",options(value=320,coefficient=1000));
    a=mpboundary(a,"T","outlet","outlet");
    a=mpcoupling(a,"fluid_transport","flow","T");
    record result=mpsolve(mpstudy(a,"flow,T",options(tolerance=1e-10)));
    return mpresult(result,"T");
}
record slow=heated(m,"25000*y*(0.0004-y)");
record fast=heated(m,"50000*y*(0.0004-y)");
matrix y=reshape(linspace(0,400,41),41,1);
matrix pts=[0.001*ones(41,1),1e-6*y];
matrix a1=reshape(mpprobe(slow,pts),41,1);
matrix a2=reshape(mpprobe(fast,pts),41,1);
assert(a1(21)>a2(21) && a2(21)>300 && a1(1)<320);
assert(abs(fast.balance)<1e-5*abs(fast.inflow));
display("Outlet mid-height temperatures (K)",a1(21),a2(21));
display("Net gain and heat imbalance (W)",fast.outflow-fast.inflow,fast.balance);

figure(1);
clf();
subplot(1,2,1);
mpplot(slow);
plotstyle(options(context_visible=false,legend_visible=false,
    color_map=[0.16,0.17,0.40;0.11,0.35,0.55;0.09,0.56,0.59;0.32,0.75,0.50;0.79,0.88,0.39;1.00,0.92,0.53],color_limits=[300,316]));
xlabel("x (m)");
ylabel("y (m)");
title("Temperature (K)");
subplot(1,2,2);
plot(y,a1);
hold("on");
plot(y,a2);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("1 mm/s","2 mm/s",options(position=[0.65,0.80],columns=2,font_size=10));
xlabel("Height (micrometres)");
ylabel("Temperature (K)");
title("Outlet temperature");
