% Taper the lid speed smoothly to zero at both corners. Its maximum
% is 1 m/s at x=0.5, giving Re=100 for the inertial case.
record grid=cadmesh(cadrectangle(0,0,1,1),0.11);
record m=mpcomponent(mpmodel("Lid-driven cavity"),"tank",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"lid","boundary",options(box=[0,1,0,1,1,0]));
m=mpmaterial(m,"liquid","fluid",options(density=1,dynamic_viscosity=0.01));
record base=mpphysics(m,"creeping_flow","flow");
base=mpboundary(base,"flow","lid","velocity",options(x="16*x*x*(1-x)*(1-x)",y="0"));
record viscous=mpsolve(mpstudy(base,"flow"));

m=mpphysics(m,"laminar_flow","flow");
m=mpboundary(m,"flow","lid","velocity",options(x="16*x*x*(1-x)*(1-x)",y="0"));
record sol=mpsolve(mpstudy(m,"flow",options(method="newton",continuation=4)));

% A rightward lid drives a return current near the floor.
matrix y=reshape(linspace(0,1,51),51,1);
matrix line_pts=[0.5*ones(51,1),y];
matrix u=mpprobe(sol,line_pts);
matrix u0=mpprobe(viscous,line_pts);
assert(sol.converged==1 && u(11,1)<0 && u(end,1)>0.95);
assert(norm(u(:,1)-u0(:,1))>0.01);
display("Horizontal component at mid-height (m/s), Stokes and laminar",u0(26,1),u(26,1));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="speed",seeds=[0.5,0.96;0.5,0.9;0.5,0.82;0.5,0.75;0.50,0.08],streamline_step=0.012,max_steps=260));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false,
    color_map=[0.16,0.17,0.40;0.11,0.35,0.55;0.09,0.56,0.59;0.32,0.75,0.50;0.79,0.88,0.39;1.00,0.92,0.53],color_limits=[0,1]));
xlabel("x (m)");
ylabel("y (m)");
title("Lid flow (m/s)");
subplot(1,2,2);
plot(y,u0(:,1));
hold("on");
plot(y,u(:,1));
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Stokes","Re = 100",options(position=[0.35,0.82],columns=2,font_size=10));
xlabel("Height (m)");
ylabel("x-velocity (m/s)");
title("Vertical centreline");
