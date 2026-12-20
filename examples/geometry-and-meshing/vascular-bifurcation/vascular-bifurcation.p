% Split one inlet into two outlets and identify the three end faces.
% The lengths and radii are in millimetres. The geometry is idealised.
real inlet_radius=1.4;
real inlet_length=9;
real left_length=10;
real right_length=8;
real left_angle=37*acos(-1)/180;
real right_angle=52*acos(-1)/180;
real left_share=0.58;

% Allocate the cube of the inlet radius between the daughters. This
% geometric choice differs from the fraction of flow carried by each tube.
assert(left_share>0 && left_share<1);
real left_radius=inlet_radius*left_share^(1.0/3);
real right_radius=inlet_radius*(1-left_share)^(1.0/3);
assert(abs(left_radius^3+right_radius^3-inlet_radius^3)<1e-10);

% The trunk rises along z. Turn both outlet cylinders about y, then join
% them inside a slightly enlarged spherical junction at the origin.
record inlet=cadcylinder(0,0,-inlet_length,inlet_radius,inlet_length);
record hub=cadsphere(0,0,0,1.22*inlet_radius);
record left=cadrotate(cadcylinder(0,0,0,left_radius,left_length),
                      0,0,0,0,1,0,-left_angle);
record right=cadrotate(cadcylinder(0,0,0,right_radius,right_length),
                       0,0,0,0,1,0,right_angle);
record lumen=cadunion(cadunion(inlet,hub),cadunion(left,right));
assert(lumen.solids==1);

% Reduce the target size near the junction. The same controls are used
% on both passes so only the end-face labels change.
real h=0.52;
matrix near_fork=[-2.3,-2,-2,2.3,2,2.3,0.34];
record first_grid=cadmesh(lumen,h,options(refine_box=near_fork));
matrix patches=cadgroups(first_grid,"boundary");
real inlet_tag=0;
real left_tag=0;
real right_tag=0;
for (row=1:size(patches,1)) {
    % Boundary columns 3..5 and 6..8 give the minimum and maximum corners.
    % Only the end caps lie entirely beyond these three separation planes.
    if (abs(patches(row,8)+inlet_length)<1e-7) {
        inlet_tag=patches(row,1);
    }
    if (patches(row,6)<-0.65*left_length*sin(left_angle)) {
        left_tag=patches(row,1);
    }
    if (patches(row,3)>0.65*right_length*sin(right_angle)) {
        right_tag=patches(row,1);
    }
}
assert(inlet_tag>0 && left_tag>0 && right_tag>0);
record grid=cadmesh(lumen,h,options(refine_box=near_fork,
    boundary_map=[inlet_tag,101;left_tag,102;right_tag,103]));
assert(grid.dimension==3 && grid.min_quality>0);
assert(abs(grid.measure-lumen.volume)/lumen.volume<0.06);
matrix labelled=cadgroups(grid,"boundary");
real terminals=0;
for (row=1:size(labelled,1)) {
    if (labelled(row,1)>=101 && labelled(row,1)<=103) {
        terminals=terminals+1;
    }
}
assert(terminals==3);

% A separate straight-tube calculation gives a reference flow split.
% Assume the same viscosity and pressure drop in each daughter tube.
% Poiseuille conductance is proportional to radius^4 / length.
real left_weight=left_radius^4/left_length;
real right_weight=right_radius^4/right_length;
real left_fraction=left_weight/(left_weight+right_weight);
real right_fraction=right_weight/(left_weight+right_weight);
assert(abs(left_fraction+right_fraction-1)<1e-12);
display("Outlet flow fractions from the tube model",left_fraction,right_fraction);
display("Inlet 101, left outlet 102, right outlet 103",labelled);
display("CAD and mesh volumes (mm^3)",lumen.volume,grid.measure);
display("Tetrahedra and minimum quality",grid.cell_count,grid.min_quality);

figure(1);
clf();
cadplot(grid);
plotstyle(options(context_visible=false,legend_visible=false,line_width=1.0));
title("Vascular bifurcation");
figcamera(1,1,options(azimuth=-18,elevation=17));
