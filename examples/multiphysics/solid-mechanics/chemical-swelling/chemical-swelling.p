% In a unit square c=2+x^2-y^2 solves stationary diffusion because
% its second derivatives in x and y cancel. Set the trace on all edges.
record grid=cadmesh(cadrectangle(0,0,1,1),0.12);
record m=mpcomponent(mpmodel("Chemical swelling"),"sample",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"edges","boundary");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"bottom","boundary",options(box=[0,0,0,1,0,0]));
m=mpmaterial(m,"gel","body",options(young_modulus=1e6,poisson_ratio=0.3));
m=mpphysics(m,"transport_diluted_species","c",options(diffusivity=0.1,initial=2));
m=mpboundary(m,"c","edges","fixed",options(value="2+x*x-y*y",unit="mol/m^3"));
record species=mpsolve(mpstudy(m,"c",options(order=2)));

% The linear swelling coefficient beta has units m^3/mol.
% Relative to c=2, the lower-right part expands and the upper-left contracts.
m=mpphysics(m,"solid_mechanics","u",options(mode="plane_stress"));
m=mpboundary(m,"u","left","roller",options(axis="x"));
m=mpboundary(m,"u","bottom","roller",options(axis="y"));
m=mpcoupling(m,"chemical_swelling","c","u",options(beta=0.003,
    reference_concentration=2,solution=species));
record sol=mpsolve(mpstudy(m,"u",options(order=2)));

% A stress-free displacement has u_x=beta*(x^3/3-x*y^2),
% u_y=beta*(x^2*y-y^3/3). Check both along y=0.5 m.
matrix x=reshape(linspace(0,1,51),51,1);
matrix u=mpprobe(sol,[x,0.5*ones(51,1)]);
matrix ux=0.003*((x.^3)/3-0.25*x);
matrix uy=0.003*(0.5*(x.^2)-1/24);
matrix err_x=max(abs(u(:,1)-ux));
matrix err_y=max(abs(u(:,2)-uy));
assert(sol.converged==1 && err_x(1)<1e-5 && err_y(1)<1e-5);
display("Maximum x and y displacement errors (m)",err_x(1),err_y(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="displacement_x",deformation_scale=100,show_original=false));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Horizontal motion (m), 100x");
subplot(1,2,2);
plot(x,1e6*(u(:,1)-ux));
hold("on");
plot(x,1e6*(u(:,2)-uy));
hold("off");
plotstyle(options(context_visible=false,line_width=2));
ylim([-0.16,0.21]);
legend("x","y",options(position=[0.50,0.86],columns=2,font_size=10));
xlabel("x (m)");
ylabel("Error (micrometres)");
title("Midline displacement error");
