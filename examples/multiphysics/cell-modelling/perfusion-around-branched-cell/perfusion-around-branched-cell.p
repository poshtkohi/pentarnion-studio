% A scaled flow chamber contains a round body and two processes.
% The shell cut out of the chamber becomes a reactive no-slip wall.
record soma=cadsphere(0,0,0,0.46);
record stem=cadrotate(cadcylinder(0,0,0,0.22,1.2),0,0,0,0,1,0,acos(-1)/2);
record branch=cadrotate(cadcylinder(0,0,0,0.22,1.1),0,0,0,-1,0.4,0,1.3);
record cell_shape=cadunion(cadunion(soma,stem),branch);
record chamber=caddifference(cadbox(-2,-1.5,-1,4,3,2),cell_shape);
record grid=cadmesh(chamber,0.75,
    options(refine_box=[-0.6,-0.6,-0.5,1.25,1.25,0.5,0.26]));
record m=mpcomponent(mpmodel("Perfusion"),"chamber",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"inlet","boundary",options(box=[-2,-1.5,-1,-2,1.5,1]));
m=mpselect(m,"outlet","boundary",options(box=[2,-1.5,-1,2,1.5,1]));
m=mpselect(m,"surface","boundary",options(box=[-0.55,-0.55,-0.55,1.25,1.25,0.65]));
m=mpmaterial(m,"liquid","fluid",options(density=1,dynamic_viscosity=1));
m=mpphysics(m,"creeping_flow","flow");
m=mpboundary(m,"flow","inlet","velocity",options(x="0.1*(1-y*y/2.25)*(1-z*z)",y="0",z="0"));
m=mpboundary(m,"flow","outlet","pressure",options(value=0));
m=mpboundary(m,"flow","surface","no_slip");

% Concentration is in mol/m^3. A linear uptake coefficient of 0.02 m/s
% multiplies the concentration at the surface to give outward flux.
m=mpphysics(m,"transport_diluted_species","c",options(diffusivity=0.1,initial=1));
m=mpboundary(m,"c","inlet","inlet",options(value=1));
m=mpboundary(m,"c","outlet","outlet");
m=mpboundary(m,"c","surface","robin",options(value=0,coefficient=0.02));
m=mpcoupling(m,"fluid_transport","flow","c");
record sol=mpsolve(mpstudy(m,"flow,c",options(solver="direct")));
record tracer=mpresult(sol,"c");
assert(sol.converged==1 && tracer.uptake>0 && tracer.outflow>0);
assert(abs(tracer.inflow-tracer.outflow-tracer.uptake)<1e-6);
assert(tracer.uptake/tracer.inflow>0.10 && tracer.uptake/tracer.inflow<0.40);
display("Tracer fed, discharged and absorbed (mol/s)",tracer.inflow,tracer.outflow,tracer.uptake);
display("Fraction absorbed",tracer.uptake/tracer.inflow);

% Probe in the fluid alongside the body. Avoid points inside the solid.
matrix x=reshape(linspace(-1.9,1.9,41),41,1);
matrix c=reshape(mpprobe(tracer,[x,-0.6*ones(41,1),zeros(41,1)]),41,1);

figure(1);
clf();
subplot(1,2,1);
mpslice(tracer,options(quantity="values",plane="xy",position=0.12,planar=true));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false,
    color_map=[0.16,0.17,0.40;0.11,0.35,0.55;0.09,0.56,0.59;0.32,0.75,0.50;0.79,0.88,0.39;1.00,0.92,0.53],color_limits=[0.65,1]));
xlabel("x (m)");
ylabel("y (m)");
title("Tracer (mol/m^3)");
subplot(1,2,2);
plot(x,c);
plotstyle(options(context_visible=false,line_width=2,legend_visible=false));
xlabel("Axial position (m)");
ylabel("Concentration (mol/m^3)");
title("Tracer beside the cell");
