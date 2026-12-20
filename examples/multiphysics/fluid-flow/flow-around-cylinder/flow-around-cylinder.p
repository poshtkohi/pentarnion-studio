% DFG 2D-1 cylinder geometry and inlet. A 0.3 m/s peak gives a 0.2 m/s
% mean and Reynolds number 20 based on a 0.1 m cylinder diameter.
record duct=cadrectangle(0,0,2.2,0.41);
record section=caddifference(duct,caddisk(0.2,0.2,0.05));
record grid=cadmesh(section,0.075,options(geometry_order=2,
    refine_box=[0.12,0.10,-0.1,0.4,0.30,0.1,0.007]));
record m=mpcomponent(mpmodel("DFG cylinder"),"channel",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"inlet","boundary",options(box=[0,0,0,0,0.41,0]));
m=mpselect(m,"outlet","boundary",options(box=[2.2,0,0,2.2,0.41,0]));
m=mpselect(m,"post","boundary",options(box=[0.14,0.14,0,0.26,0.26,0]));
m=mpmaterial(m,"liquid","fluid",options(density=1,dynamic_viscosity=0.001));
m=mpphysics(m,"laminar_flow","flow");
m=mpboundary(m,"flow","post","no_slip");
m=mpboundary(m,"flow","outlet","pressure",options(value=0));
m=mpboundary(m,"flow","inlet","velocity",options(x="1.2*y*(0.41-y)/(0.41*0.41)",y="0"));
record sol=mpsolve(mpstudy(m,"flow",options(method="newton",solver="direct",continuation=2)));

% Integrate the force exerted on the post. Drag and lift use a dynamic
% pressure of 0.02 Pa and a projected area of 0.1 m^2.
matrix force=mpforce(sol,"post");
matrix coeffs=force/(0.5*0.2^2*0.1);
matrix ends=mpprobe(sol,[0.15,0.2;0.25,0.2],options(quantity="pressure"));
real dp=ends(1)-ends(2);
real drag_error=abs(coeffs(1)/5.579535-1);
real throughput=mpflowrate(sol,"outlet");
assert(sol.converged==1 && abs(throughput-0.082)<1e-5);
assert(drag_error<0.05 && abs(dp-0.11752)<0.005);
% A small net lift is especially sensitive to resolution near the wall.
assert(abs(coeffs(2)-0.010619)<0.02);
display("Drag and lift coefficients, pressure drop (Pa)",coeffs,dp);
display("DFG reference",5.579535,0.010619,0.11752);
display("Relative drag error",drag_error);

matrix x=reshape(linspace(0.252,1.2,80),80,1);
matrix wake=mpprobe(sol,[x,0.2*ones(80,1)]);

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="speed",seeds=[0.01,0.05;0.01,0.14;0.01,0.24;0.01,0.35],streamline_step=0.01,max_steps=235));
axis("equal");
xlim([0,0.53]);
ylim([0,0.41]);
plotstyle(options(context_visible=false,legend_visible=false,
    color_map=[0.16,0.17,0.40;0.11,0.35,0.55;0.09,0.56,0.59;0.32,0.75,0.50;0.79,0.88,0.39;1.00,0.92,0.53],color_limits=[0,0.5]));
xlabel("x (m)");
ylabel("y (m)");
title("Speed (m/s)");
subplot(1,2,2);
plot(x,wake(:,1));
plotstyle(options(context_visible=false,line_width=2,legend_visible=false));
xlabel("Streamwise position (m)");
ylabel("Axial velocity (m/s)");
title("Wake recovery");
