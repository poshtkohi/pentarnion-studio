% Idealised cell with four primary processes and two bifurcations.
% Coordinates and radii are in micrometres. This is a geometry test.
% Fragment the complete body to retain a shared nuclear boundary.
real nucleus_radius=2.3;
real h=0.60;
assert(nucleus_radius>0 && nucleus_radius<5);

% Each tapered segment starts on the positive z axis. Rotate it onto the
% vector from a to b, then translate its base to a. The segments used
% here all have a nonzero projection into the xy plane.
function record branch_segment(matrix a, matrix b, real r0, real r1) {
    real dx=b(1)-a(1);
    real dy=b(2)-a(2);
    real dz=b(3)-a(3);
    real length_um=sqrt(dx*dx+dy*dy+dz*dz);
    record taper=cadcone(0,0,0,r0,r1,length_um);
    record oriented=cadrotate(taper,0,0,0,-dy,dx,0,acos(dz/length_um));
    return cadtranslate(oriented,a(1),a(2),a(3));
}

% Overlap the soma and each parent, and embed each daughter in its parent.
record soma=cadsphere(0,0,0,5);
record east=cadunion(soma,branch_segment([3,0,0],[11,0,1],1.25,0.91));
record east_a=cadunion(east,branch_segment([10.12,0,0.89],[16,4,3],0.72,0.48));
record east_b=cadunion(east_a,branch_segment([10.12,0,0.89],[17,-3,0],0.72,0.48));

record west=cadunion(east_b,branch_segment([-3,0,0],[-10,1,0],1.25,0.91));
record west_a=cadunion(west,branch_segment([-9.23,0.89,0],[-15,4,2],0.72,0.48));
record west_b=cadunion(west_a,branch_segment([-9.23,0.89,0],[-14,-3,-2],0.72,0.48));

record north=cadunion(west_b,branch_segment([0,3,0],[1,12,-1],1.25,0.58));
record cell_body=cadunion(north,branch_segment([0,-3,0],[-2,-13,2],1.25,0.58));
assert(cell_body.solids==1);

% The nucleus occupies part of the soma. Fragmentation retains both
% compartments and counts the nuclear surface once in the CAD area.
record nucleus=cadsphere(0,0,0,nucleus_radius);
record model=cadfragment(cell_body,nucleus);
assert(model.solids==2 && abs(model.volume-cell_body.volume)<1e-6);
assert(abs(nucleus.volume-4*acos(-1)*nucleus_radius^3/3)<1e-6);
assert(abs(model.area-cell_body.area-4*acos(-1)*nucleus_radius^2)<1e-6);

% Mesh the intact domain before making the cutaway for display.
record grid=cadmesh(model,h);
matrix domains=cadgroups(grid,"region");
matrix shared=cadgroups(grid,"interface");
assert(size(shared,1)==1 && shared(1,2)==grid.interface_count);
real volume_error=abs(grid.measure-model.volume)/model.volume;
assert(size(domains,1)==2 && grid.interface_count>0);
assert(grid.min_quality>0 && volume_error<0.04);
display("Nucleus and cytoplasm volumes (um^3)",nucleus.volume,model.volume-nucleus.volume);
display("Nodes, tetrahedra and interface triangles",grid.node_count,grid.cell_count,grid.interface_count);
display("CAD and mesh volumes (um^3)",model.volume,grid.measure);
display("Relative volume error (%) and minimum quality",100*volume_error,grid.min_quality);

% Open only the top of the soma, leaving the processes and nucleus intact.
% The outer rim of the window lies beyond the nuclear radius.
real aperture=(5+nucleus_radius)/2;
record window_tool=cadcylinder(0,0,0,aperture,7);
record opened=caddifference(cell_body,window_tool);
record view_body=cadunion(opened,nucleus);
figure(1);
clf();
cadplot(view_body,0.67);
matrix extent=cell_body.bounds;
xlim([extent(1)-0.5,extent(4)+0.5]);
ylim([extent(2)-0.5,extent(5)+0.5]);
zlim([extent(3)-0.5,extent(6)+0.5]);
plotstyle(options(context_visible=false,legend_visible=false,line_width=1.0));
title("Branched cell with an exposed nucleus");
figcamera(1,1,options(azimuth=-10,elevation=68));
