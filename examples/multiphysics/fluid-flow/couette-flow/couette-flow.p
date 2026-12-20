% In simple shear the horizontal velocity increases linearly from 0 to
% 0.5 m/s. The moving top feels a force opposing its motion.
record grid=cadmesh(cadrectangle(0,0,2,1),0.24);
record m=mpcomponent(mpmodel("Couette flow"),"channel",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"inlet","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"outlet","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"liquid","fluid",options(density=1,dynamic_viscosity=2));
m=mpphysics(m,"creeping_flow","flow");
m=mpselect(m,"lid","boundary",options(box=[0,1,0,2,1,0]));
m=mpboundary(m,"flow","inlet","velocity",options(x="0.5*y",y="0"));
m=mpboundary(m,"flow","outlet","velocity",options(x="0.5*y",y="0"));
m=mpboundary(m,"flow","lid","velocity",options(value=[0.5,0]));
record sol=mpsolve(mpstudy(m,"flow"));
matrix y=reshape(linspace(0,1,41),41,1);
matrix u=mpprobe(sol,[ones(41,1),y]);
matrix drag=mpforce(sol,"lid");
assert(sol.converged==1 && norm(u(:,1)-0.5*y)<1e-6);
assert(abs(drag(1)+2)<1e-5 && abs(mpflowrate(sol,"outlet")-0.25)<1e-7);
display("Force on top wall (N)",drag);
display("Velocity profile error norm (m/s)",norm(u(:,1)-0.5*y));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="velocity_x",vectors="velocity",max_arrows=36));
plotstyle(options(context_visible=false,legend_visible=false,
    color_map=[0.16,0.17,0.40;0.11,0.35,0.55;0.09,0.56,0.59;0.32,0.75,0.50;0.79,0.88,0.39;1.00,0.92,0.53],color_limits=[0,0.5]));
xlabel("x (m)");
ylabel("y (m)");
title("Velocity (m/s)");
subplot(1,2,2);
plot(y,u(:,1));
axis([0,1,0,0.5]);
plotstyle(options(context_visible=false,line_width=2,legend_visible=false));
xlabel("Height (m)");
ylabel("Velocity (m/s)");
title("Shear profile");
