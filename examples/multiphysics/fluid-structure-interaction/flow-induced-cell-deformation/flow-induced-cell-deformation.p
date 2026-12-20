% The fluid lies above an elastic layer. Both sides of the interface
% span x=0 to 2 m at y=0 with unit thickness and different mesh sizes.
record grid=cadmesh(cadrectangle(0,0,2,1),0.18);
record m=mpcomponent(mpmodel("Flow above a layer"),"channel",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"inlet","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"outlet","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"liquid","fluid",options(density=1,dynamic_viscosity=1));
m=mpphysics(m,"creeping_flow","flow");
m=mpselect(m,"base","boundary",options(box=[0,0,0,2,0,0]));
m=mpboundary(m,"flow","inlet","pressure",options(value=10));
m=mpboundary(m,"flow","outlet","pressure",options(value=0));
m=mpboundary(m,"flow","base","no_slip");
record flow=mpsolve(mpstudy(m,"flow"));
matrix load_vec=mpforce(flow,"base");

% Transfer the fluid load to the top of a bonded elastic layer.
record slab=cadmesh(cadrectangle(0,-0.4,2,0.4),0.12);
record s=mpcomponent(mpmodel("Cell layer"),"layer",slab);
s=mpselect(s,"body","region");
s=mpselect(s,"top","boundary",options(box=[0,0,0,2,0,0]));
s=mpselect(s,"support","boundary",options(box=[0,-0.4,0,2,-0.4,0]));
s=mpmaterial(s,"soft","body",options(young_modulus=1000,poisson_ratio=0.35));
s=mpphysics(s,"solid_mechanics","u",options(mode="plane_strain"));
s=mpboundary(s,"u","support","fixed");
s=mpcoupling(s,"fluid_load","flow","u",options(solution=flow,from_boundary="base",to_boundary="top"));
record sol=mpsolve(mpstudy(s,"u",options(order=2)));
matrix reaction=mpforce(sol,"support");
assert(sol.converged==1 && load_vec(1)>0 && load_vec(2)<0);
assert(norm(reaction+load_vec)<1e-5*norm(load_vec));
display("Fluid force and support reaction (N)",load_vec,reaction);
display("Relative force imbalance",norm(reaction+load_vec)/norm(load_vec));

matrix x=reshape(linspace(0,2,51),51,1);
matrix u=mpprobe(sol,[x,zeros(51,1)]);

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="von_mises",deformation_scale=20,show_original=true));
plotstyle(options(context_visible=false,legend_visible=false,
    color_map=[0.16,0.17,0.40;0.11,0.35,0.55;0.09,0.56,0.59;0.32,0.75,0.50;0.79,0.88,0.39;1.00,0.92,0.53]));
xlabel("x (m)");
ylabel("y (m)");
title("Stress (Pa), 20x");
subplot(1,2,2);
plot(x,1000*u(:,1));
hold("on");
plot(x,1000*u(:,2));
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Axial","Vertical",options(position=[0.34,0.36],columns=2,font_size=10));
xlabel("Position (m)");
ylabel("Displacement (mm)");
title("Wall motion");
