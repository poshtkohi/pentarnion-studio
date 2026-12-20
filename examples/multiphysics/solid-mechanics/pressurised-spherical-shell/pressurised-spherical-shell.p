% Use one octant of a thick sphere. Both radii and the displacement
% use metres. Positive pressure pushes into the wall, away from the cavity.
record shell=caddifference(cadsphere(0,0,0,1),cadsphere(0,0,0,0.5));
record part=cadintersect(shell,cadbox(0,0,0,1.2,1.2,1.2));
record grid=cadmesh(part,0.20,options(geometry_order=2));

% Select the complete inner face from its maximum coordinates.
% The symmetry planes and outer wall all extend beyond radius 0.5.
matrix patches=cadgroups(grid,"boundary");
real inner_tag=0;
for (row=1:size(patches,1)) {
    if (patches(row,6)<0.51 && patches(row,7)<0.51 && patches(row,8)<0.51) {
        inner_tag=patches(row,1);
    }
}
assert(inner_tag>0);
record m=mpcomponent(mpmodel("Pressurised sphere"),"part",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"inside","boundary",options(tags=inner_tag));
m=mpselect(m,"cut_x","boundary",options(box=[-1e-7,-1e-7,-1e-7,1e-7,1.01,1.01]));
m=mpselect(m,"cut_y","boundary",options(box=[-1e-7,-1e-7,-1e-7,1.01,1e-7,1.01]));
m=mpselect(m,"cut_z","boundary",options(box=[-1e-7,-1e-7,-1e-7,1.01,1.01,1e-7]));
m=mpmaterial(m,"wall","body",options(young_modulus=1e8,poisson_ratio=0.25));
m=mpphysics(m,"solid_mechanics","u",options(mode="3d"));
m=mpboundary(m,"u","cut_x","roller",options(axis="x"));
m=mpboundary(m,"u","cut_y","roller",options(axis="y"));
m=mpboundary(m,"u","cut_z","roller",options(axis="z"));
m=mpboundary(m,"u","inside","pressure",options(value=1e5,unit="Pa"));
record sol=mpsolve(mpstudy(m,"u",options(order=2)));
% Solve on the same mesh with linear displacement for comparison.
record linear=mpsolve(mpstudy(m,"u",options(order=1)));

% Project displacements onto the unit diagonal and test the Lame solution.
matrix radius=reshape(linspace(0.52,0.98,41),41,1);
matrix coord=radius/sqrt(3);
matrix displ=mpprobe(sol,[coord,coord,coord]);
matrix radial=(displ(:,1)+displ(:,2)+displ(:,3))/sqrt(3);
matrix p1=mpprobe(linear,[coord,coord,coord]);
matrix linear_radial=(p1(:,1)+p1(:,2)+p1(:,3))/sqrt(3);
real amplitude=1e5/(2^3-1);
matrix reference=amplitude*(0.50*radius+0.625*(radius.^(-2)))/1e8;
matrix worst=max(abs(radial-reference));
matrix linear_worst=max(abs(linear_radial-reference));
assert(worst(1)<linear_worst(1));
assert(sol.converged==1 && radial(1)>radial(end) && radial(end)>0);
assert(worst(1)/reference(1)<0.08);
display("Maximum errors (m), linear and quadratic",linear_worst(1),worst(1));
display("Radial displacement near the cavity (m)",radial(1),reference(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="displacement",deformation_scale=100,show_original=false));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=126,elevation=26));
title("Displacement (m), 100x");
subplot(1,2,2);
plot(radius,1e6*(linear_radial-reference));
hold("on");
plot(radius,1e6*(radial-reference));
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Linear","Quadratic",options(position=[0.68,0.25],columns=2,font_size=10));
xlabel("Radius (m)");
ylabel("Signed error (micrometres)");
title("Error in radial expansion");
