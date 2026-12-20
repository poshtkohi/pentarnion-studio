% Two inlets merge into a channel with two bends and staggered posts.
% The solid is the fluid space. Lengths are in mm and 1 mm^3 is 1 microlitre.
real w=0.8;
real depth=0.35*w;
real post_radius=0.23*w;
real inlet_flow=12.0;  % microlitres per minute at each inlet
assert(w>0 && depth>0 && inlet_flow>0 && post_radius>0 && post_radius<0.4*w);

% Trace the fluid perimeter clockwise in channel widths. The gap between
% the two mouths is 0.2*w. Each inlet is 0.4*w wide and 2*w long.
matrix perimeter=w*[-2,3;7,3;7,0;1,0;1,-1;7,-1;7,-2;0,-2;
                    0,1;6,1;6,2;-2,2;-2,2.4;0,2.4;0,2.6;-2,2.6];
record footprint=cadpolygon(perimeter);

% Offset the posts to alternate the larger gap. Flow can divide around each
% post and rejoin downstream. Cutting before extrusion keeps the bores open.
matrix centres=w*[1.8,2.6;4.5,2.4;4.5,0.6;2.4,0.4;2.4,-1.4;5.0,-1.6];
for (idx=1:size(centres,1)) {
    record disk=caddisk(centres(idx,1),centres(idx,2),post_radius);
    footprint=caddifference(footprint,disk);
}
record fluid=cadextrude(footprint,0,0,depth);
real gross_area=(3*7+2+2*2*0.4)*w*w;
real open_area=gross_area-size(centres,1)*acos(-1)*post_radius^2;
assert(fluid.solids==1 && abs(fluid.volume-open_area*depth)<1e-8);

% Resolve both inlets with smaller elements near the merger.
record grid=cadmesh(fluid,0.21*w,options(refine_box=[-2*w,2*w,-depth,0.6*w,3*w,2*depth,0.12*w]));
assert(grid.dimension==3 && grid.min_quality>0);
assert(abs(grid.measure-fluid.volume)<0.02*fluid.volume);

% Find the two inlet patches and the outlet by position, so that the tags
% can be used in a later flow study even if the mesher renumbers the faces.
matrix patches=cadgroups(grid,"boundary");
real upper_port=0;
real lower_port=0;
real exit_port=0;
for (row=1:size(patches,1)) {
    real left_x=patches(row,3);
    real right_x=patches(row,6);
    if (abs(left_x+2*w)<1e-8 && abs(right_x+2*w)<1e-8) {
        if (patches(row,4)>2.5*w) {
            upper_port=patches(row,1);
        } else {
            lower_port=patches(row,1);
        }
    }
    if (abs(left_x-7*w)<1e-8 && abs(right_x-7*w)<1e-8 && patches(row,7)<0) {
        exit_port=patches(row,1);
    }
}
assert(upper_port>0 && lower_port>0 && exit_port>0 && upper_port!=lower_port);
display("Upper inlet, lower inlet and outlet tags",upper_port,lower_port,exit_port);

% The nominal residence time is the available volume divided by total flow.
% It gives a timescale for an experiment. Mixing efficiency needs a transport solve.
real residence_s=60*fluid.volume/(2*inlet_flow);
display("Fluid volume (microlitres)",fluid.volume);
display("Nominal residence time (s)",residence_s);
display("Tetrahedra and minimum quality",grid.cell_count,grid.min_quality);

figure(1);
clf();
cadplot(grid);
matrix extent=fluid.bounds;
xlim([extent(1)-0.25*w,extent(4)+0.25*w]);
ylim([extent(2)-0.25*w,extent(5)+0.25*w]);
zlim([-w,depth+w]);
plotstyle(options(context_visible=false,legend_visible=false,line_width=1.1));
title("Serpentine micromixer");
figcamera(1,1,options(azimuth=-13,elevation=61));
