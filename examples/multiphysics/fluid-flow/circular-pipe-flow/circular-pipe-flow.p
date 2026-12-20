% Flow along the z axis. The two end profiles are zero at the true rim.
% Preserve curvature at midside nodes when making the tetrahedral grid.
% Toggle this option to see 3D streamtubes coloured by speed.
boolean show_tubes=false;
record pipe=cadcylinder(0,0,0,0.5,1);
record grid=cadmesh(pipe,0.20,options(geometry_order=2));
record m=mpcomponent(mpmodel("Circular pipe"),"pipe",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"inlet","boundary",options(box=[-0.51,-0.51,0,0.51,0.51,0]));
m=mpselect(m,"outlet","boundary",options(box=[-0.51,-0.51,1,0.51,0.51,1]));
m=mpmaterial(m,"liquid","fluid",options(density=1,dynamic_viscosity=1));
m=mpphysics(m,"creeping_flow","flow");
m=mpboundary(m,"flow","inlet","velocity",options(x="0",y="0",z="1-4*(x*x+y*y)"));
m=mpboundary(m,"flow","outlet","velocity",options(x="0",y="0",z="1-4*(x*x+y*y)"));
record sol=mpsolve(mpstudy(m,"flow",options(solver="direct")));

% Probe away from the faceted rim. The mean speed of the exact profile
% is half its peak. Its area integral is pi*R^2/2.
matrix radius=reshape(linspace(0,0.48,41),41,1);
matrix u=mpprobe(sol,[radius,zeros(41,1),0.5*ones(41,1)]);
matrix exact=1-4*radius.^2;
real rate=mpflowrate(sol,"outlet");
real rel=abs(rate/(acos(-1)/8)-1);
matrix err=max(abs(u(:,3)-exact));
assert(sol.converged==1 && rel<0.005 && err(1)<0.01);
display("Outlet flow (m^3/s), relative error",rate,rel);
display("Largest sampled speed error (m/s)",err(1));

figure(1);
clf();
subplot(1,2,1);
if (show_tubes) {
    matrix seeds=[0,0,0.01;0.2,0,0.01;-0.2,0,0.01;0,0.2,0.01;0,-0.2,0.01;
        0.27,0.27,0.01;-0.27,0.27,0.01;0.27,-0.27,0.01;-0.27,-0.27,0.01];
    mpplot(sol,options(quantity="speed",seeds=seeds,streamline_step=0.02,
        max_steps=60,tube_radius=0.023));
    figcamera(1,1,options(azimuth=28,elevation=35));
    zlabel("z (m)");
    title("Tube speed (m/s)");
} else {
    mpslice(sol,options(quantity="velocity_z",plane="xy",position=0.5,planar=true));
    axis("equal");
    title("Axial speed (m/s)");
}
plotstyle(options(context_visible=false,legend_visible=false,
    color_map=[0.16,0.17,0.40;0.11,0.35,0.55;0.09,0.56,0.59;0.32,0.75,0.50;0.79,0.88,0.39;1.00,0.92,0.53],color_limits=[0,1]));
xlabel("x (m)");
ylabel("y (m)");
subplot(1,2,2);
plot(radius,1000*(u(:,3)-exact));
plotstyle(options(context_visible=false,line_width=2,legend_visible=false));
xlabel("Radius (m)");
ylabel("Velocity error (mm/s)");
title("Radial comparison");
