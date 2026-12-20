% Reconstruct a pyramidal arbor from a short centreline table.
% The dimensions are illustrative micrometres. This is a synthetic neuron.
real soma_radius=3.3;
real h=0.50;
real joint_scale=1.13;

% Rows are [parent row, x, y, z, process radius]. Row 1 is the root.
% Every parent precedes its daughters, so one forward traversal suffices.
% Rows 2..12 form the apical tree, rows 13..20 the basal processes.
matrix nodes=[
     0,  0,  0,  0, 1.35;
     1,  0.7,  6,  0.3, 1.05;
     2, -0.6, 12,  1.0, 0.87;
     3, -5, 16,  1.5, 0.65;
     4, -6, 21,  2.5, 0.41;
     4, -10, 17, -1, 0.43;
     3,  3, 17,  0, 0.61;
     7,  4, 22, -1, 0.40;
     7,  9, 19,  1, 0.44;
     2,  6,  9, -1, 0.67;
    10,  7, 13, -3, 0.42;
    10, 12, 10, -2, 0.47;
     1, -6, -2,  1, 0.82;
    13,-11,  2,  2, 0.53;
    13,-12, -5, -1, 0.50;
     1,  6, -3,  0, 0.8;
    16, 12, -1,  1, 0.49;
    16,  8, -9, -2, 0.48;
     1, -2, -6, -1, 0.70;
    19, -5,-11, -2, 0.49];

% A tapered limb runs from the parent to its child. Its axis is obtained
% by rotating the z direction around (-dy,dx,0). A slightly oversized round tip
% makes angled branches share material around the bifurcation.
record arbor=cadsphere(0,0,0,soma_radius);
real total_length=0;
matrix paths=zeros(size(nodes,1),1);
matrix branches=zeros(size(nodes,1),1);
real longest_path=0;
for (row=2:size(nodes,1)) {
    real parent=nodes(row,1);
    assert(parent>=1 && parent<row);
    real dx=nodes(row,2)-nodes(parent,2);
    real dy=nodes(row,3)-nodes(parent,3);
    real dz=nodes(row,4)-nodes(parent,4);
    assert(dx^2+dy^2>0);
    real run_length=sqrt(dx^2+dy^2+dz^2);
    real radius=nodes(row,5);
    real parent_radius=nodes(parent,5);
    assert(parent_radius>radius && radius>0);
    record taper=cadcone(0,0,0,parent_radius,radius,run_length);
    record oriented=cadrotate(taper,0,0,0,-dy,dx,0,acos(dz/run_length));
    record limb=cadtranslate(oriented,nodes(parent,2),nodes(parent,3),nodes(parent,4));
    record tip=cadsphere(nodes(row,2),nodes(row,3),nodes(row,4),joint_scale*radius);
    arbor=cadunion(arbor,cadunion(limb,tip));
    total_length=total_length+run_length;
    branches(parent)=branches(parent)+1;
    paths(row)=paths(parent)+run_length;
    if (paths(row)>longest_path) {
        longest_path=paths(row);
    }
}
real tips=0;
for (row=2:size(nodes,1)) {
    if (branches(row)==0) {
        tips=tips+1;
    }
}
assert(arbor.solids==1 && total_length>longest_path);
display("Dendritic tips",tips);
display("Total centreline and longest path (um)",total_length,longest_path);
display("Surface area per volume (1/um)",arbor.area/arbor.volume);

% Thin branches need several facets around their circumference. Compare
% the curved boundary with the volume enclosed by its flat triangles.
record grid=cadmesh(arbor,h);
real discrepancy=abs(grid.measure-arbor.volume)/arbor.volume;
assert(grid.min_quality>0 && discrepancy<0.06);
display("CAD and mesh volumes (um^3)",arbor.volume,grid.measure);
display("Relative volume error (%)",100*discrepancy);
display("Tetrahedra and minimum quality",grid.cell_count,grid.min_quality);

figure(1);
clf();
cadplot(grid);
matrix extent=arbor.bounds;
xlim([extent(1)-0.5,extent(4)+0.5]);
ylim([extent(2)-0.5,extent(5)+0.5]);
zlim([extent(3)-0.5,extent(6)+0.5]);
plotstyle(options(context_visible=false,legend_visible=false,line_width=1.0));
title("A pyramidal dendritic tree");
figcamera(1,1,options(azimuth=-4,elevation=-73));
