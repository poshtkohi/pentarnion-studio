% The outer surface of a spherical shell has the uniform velocity
% (0,0,0.01) m/s. Two symmetry cuts leave a quarter of the flow.
record shell=caddifference(cadsphere(0,0,0,3),cadsphere(0,0,0,0.5));
record part=cadintersect(shell,cadbox(0,0,-4,4,4,8));
record grid=cadmesh(part,0.8,options(geometry_order=2,
    refine_box=[-0.6,-0.6,-0.6,0.6,0.6,0.6,0.13]));

% Select both curved surfaces using the bounds of complete CAD groups.
% A small box around the core would also include nearby cut-plane facets.
matrix groups=cadgroups(grid,"boundary");
real outer_tag=0;
real core_tag=0;
for (row=1:size(groups,1)) {
    if (groups(row,6)>2 && groups(row,7)>2) {
        outer_tag=groups(row,1);
    }
    if (groups(row,8)<0.51 && groups(row,5)>-0.51) {
        core_tag=groups(row,1);
    }
}
assert(outer_tag>0 && core_tag>0 && outer_tag!=core_tag);
record m=mpcomponent(mpmodel("Sphere drag"),"shell",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"outer","boundary",options(tags=outer_tag));
m=mpselect(m,"core","boundary",options(tags=core_tag));
m=mpselect(m,"cut_x","boundary",options(box=[-1e-7,-1e-7,-3.1,1e-7,3.1,3.1]));
m=mpselect(m,"cut_y","boundary",options(box=[-1e-7,-1e-7,-3.1,3.1,1e-7,3.1]));
m=mpmaterial(m,"liquid","fluid",options(density=1,dynamic_viscosity=1));
m=mpphysics(m,"creeping_flow","flow");
m=mpboundary(m,"flow","outer","velocity",options(value=[0,0,0.01]));
m=mpboundary(m,"flow","core","no_slip");
m=mpboundary(m,"flow","cut_x","slip");
m=mpboundary(m,"flow","cut_y","slip");
record sol=mpsolve(mpstudy(m,"flow",options(solver="direct")));

% Multiply by four only for the axial force. Lateral components cancel.
matrix force=mpforce(sol,"core");
real stokes_drag=6*acos(-1)*1*0.5*0.01;
real finite_drag=stokes_drag*3732/2375;
real rel=abs(4*force(3)/finite_drag-1);
assert(sol.converged==1 && rel<0.06);
display("Drag (N), computed, finite shell, unbounded",4*force(3),finite_drag,stokes_drag);
display("Relative drag error",rel);

% At the equator u_z/U = 2A + B/s - C/s^3 + 4D*s^2 with s=r/a.
matrix r=reshape(linspace(0.52,2.9,41),41,1);
matrix u=mpprobe(sol,[r/sqrt(2),r/sqrt(2),zeros(41,1)]);
matrix s=r/0.5;
real B=-2799/2375;
real D=-63/23750;
real A=(-2*B-5*D)/3;
real C=(2*D-B)/3;
matrix exact=0.01*(2*A+B*(s.^(-1))-C*(s.^(-3))+4*D*(s.^2));

matrix error_peak=max(abs(u(:,3)-exact));
display("Largest sampled speed error (m/s)",error_peak(1));
assert(error_peak(1)<0.001);

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="velocity_z"));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false,
    color_map=[0.16,0.17,0.40;0.11,0.35,0.55;0.09,0.56,0.59;0.32,0.75,0.50;0.79,0.88,0.39;1.00,0.92,0.53],color_limits=[0,0.012]));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=120,elevation=30));
title("Axial velocity (m/s)");
subplot(1,2,2);
plot(r,1000*(u(:,3)-exact));
plotstyle(options(context_visible=false,line_width=2,legend_visible=false));
xlabel("Radius (m)");
ylabel("Velocity error (mm/s)");
title("Equatorial error");
