% With viscosity 1 Pa s and profile u=4y(1-y), the pressure gradient is
% -8 Pa/m. Imposing the developed profile at both ends lets us recover
% that gradient independently, with a free pressure datum.
record grid=cadmesh(cadrectangle(0,0,3,1),0.23);
record m=mpcomponent(mpmodel("Plane Poiseuille flow"),"channel",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"inlet","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"outlet","boundary",options(box=[3,0,0,3,1,0]));
m=mpmaterial(m,"liquid","fluid",options(density=1,dynamic_viscosity=1));
m=mpphysics(m,"creeping_flow","flow");
m=mpboundary(m,"flow","inlet","velocity",options(x="4*y*(1-y)",y="0"));
m=mpboundary(m,"flow","outlet","velocity",options(x="4*y*(1-y)",y="0"));
record sol=mpsolve(mpstudy(m,"flow"));
matrix y=reshape(linspace(0,1,41),41,1);
matrix u=mpprobe(sol,[1.5*ones(41,1),y]);
matrix exact=4*y.*(1-y);
matrix pressure=mpprobe(sol,[0.25,0.5;2.75,0.5],options(quantity="pressure"));
real px=(pressure(2)-pressure(1))/2.5;
real rate=mpflowrate(sol,"outlet");
assert(sol.converged==1 && norm(u(:,1)-exact)<1e-6);
assert(abs(px+8)<1e-5 && abs(rate-2/3)<1e-7);
assert(abs(mpflowrate(sol,"inlet")+rate)<1e-8);
display("Outlet rate (m^3/s), pressure gradient (Pa/m)",rate,px);
display("Profile error norm (m/s)",norm(u(:,1)-exact));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="pressure",vectors="velocity",max_arrows=36));
plotstyle(options(context_visible=false,legend_visible=false,
    color_map=[0.05,0.25,0.55;0.10,0.53,0.72;0.63,0.80,0.88;0.96,0.97,0.96;0.99,0.79,0.61;0.87,0.41,0.21;0.62,0.11,0.12],color_limits=[-12,12]));
xlabel("x (m)");
ylabel("y (m)");
title("Pressure (Pa)");
subplot(1,2,2);
plot(y,u(:,1));
plotstyle(options(context_visible=false,line_width=2,legend_visible=false));
xlabel("Height (m)");
ylabel("Axial speed (m/s)");
title("Mid-channel profile");
