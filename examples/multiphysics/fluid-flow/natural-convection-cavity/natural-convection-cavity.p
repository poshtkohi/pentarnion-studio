% The hot left wall warms the fluid. Gravity points downwards.
% With the chosen SI coefficients, the Rayleigh number is 1000.
record grid=cadmesh(cadrectangle(0,0,1,1),0.10);
record m=mpcomponent(mpmodel("Buoyant flow"),"tank",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"hot","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"cold","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"liquid","fluid",options(density=1,dynamic_viscosity=0.01));
m=mpphysics(m,"laminar_flow","flow");
m=mpphysics(m,"heat_transfer","T",options(conductivity=0.01,capacity=1,initial=300));
m=mpboundary(m,"T","hot","fixed",options(value=305));
m=mpboundary(m,"T","cold","fixed",options(value=295));
m=mpcoupling(m,"fluid_transport","flow","T");
m=mpcoupling(m,"buoyancy","T","flow",options(beta=0.001,reference_temperature=300,
    gravity=[0,-10]));
record sol=mpsolve(mpstudy(m,"flow,T",options(coupling="monolithic",tolerance=1e-8)));
record heat=mpresult(sol,"T");

% Compare conduction alone with the temperature transported by the flow.
matrix x=reshape(linspace(0,1,41),41,1);
matrix pts=[x,0.75*ones(41,1)];
matrix temp=reshape(mpprobe(heat,pts),41,1);
matrix turns=mpprobe(sol,[0.15,0.5;0.85,0.5]);
assert(sol.converged==1 && turns(1,2)>0 && turns(2,2)<0);
assert(temp(21)>300 && temp(21)<305);
display("Vertical velocities near hot and cold walls (m/s)",turns(:,2));
display("Temperature above centre (K), maximum speed (m/s)",temp(21),sol.max_speed);

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="speed",vectors="velocity"));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false,
    color_map=[0.16,0.17,0.40;0.11,0.35,0.55;0.09,0.56,0.59;0.32,0.75,0.50;0.79,0.88,0.39;1.00,0.92,0.53],color_limits=[0,0.04]));
xlabel("x (m)");
ylabel("y (m)");
title("Speed (m/s)");
subplot(1,2,2);
plot(x,305-10*x);
hold("on");
plot(x,temp);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Still","Moving",options(position=[0.34,0.18],columns=2,font_size=10));
xlabel("Horizontal position (m)");
ylabel("Temperature (K)");
title("Section at y = 0.75 m");
