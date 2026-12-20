% An idealised cell with one nucleus, three elongated inclusions and
% three vesicles. Each dimension uses micrometres.
real cell_radius=7.0;
real nucleus_radius=2.35;
real rod_radius=0.69;
real vesicle_radius=0.62;
real h=1.0;
real pi_val=acos(-1);

% A rod has cylindrical length L between two hemispherical end caps.
% Tilt it in the xy plane, then place its centre at (x,y,z).
function record capsule(real x,real y,real z,real angle,real radius,real L) {
    record barrel=cadcylinder(0,0,-0.5*L,radius,L);
    record tip=cadsphere(0,0,L*0.5,radius);
    record base=cadsphere(0,0,-L*0.5,radius);
    record rod=cadunion(cadunion(barrel,tip),base);
    record horizontal=cadrotate(rod,0,0,0,0,1,0,acos(-1)/2);
    return cadtranslate(cadrotate(horizontal,0,0,0,0,0,1,angle),x,y,z);
}

% The organelles are disjoint. Retain a single shape record for them
% so one fragmentation creates all shared interfaces simultaneously.
record cell_body=cadsphere(0,0,0,cell_radius);
record nucleus=cadsphere(-1.15,0,0.6,nucleus_radius);
real length_a=2.9;
real length_b=3.2;
real length_c=2.65;
record rod_a=capsule(1.8,3.55,0,-0.31,rod_radius,length_a);
record rod_b=capsule(3,-2.9,0,0.59,rod_radius,length_b);
record rod_c=capsule(-3.1,-3.43,0.35,-0.44,rod_radius,length_c);
record rods=cadunion(rod_a,cadunion(rod_b,rod_c));
record vesicle_a=cadsphere(-4.5,1.6,-0.2,vesicle_radius);
record vesicle_b=cadsphere(4.5,1.25,0.5,vesicle_radius);
record vesicle_c=cadsphere(0.2,-4.4,-0.4,vesicle_radius);
record vesicles=cadunion(vesicle_a,cadunion(vesicle_b,vesicle_c));
record inclusions=cadunion(nucleus,cadunion(rods,vesicles));
record model=cadfragment(cell_body,inclusions);
assert(inclusions.solids==7 && model.solids==8);

% The volume of a capsule equals the cylinder volume plus one sphere.
% Cross-check the total analytically and recover the cytosolic fraction.
real total_length=length_a+length_b+length_c;
real contents=pi_val*rod_radius^2*total_length+
    4*pi_val/3*(3*rod_radius^3+3*vesicle_radius^3+nucleus_radius^3);
assert(abs(inclusions.volume-contents)<1e-6);
assert(abs(model.volume-cell_body.volume)<1e-6);
% Each organelle contributes one distinct internal wall.
assert(abs(model.area-cell_body.area-inclusions.area)<1e-6);
real cytosolic_fraction=1-contents/cell_body.volume;
assert(cytosolic_fraction>0 && cytosolic_fraction<1);
display("Nucleus and cytosol volume fractions",nucleus.volume/model.volume,cytosolic_fraction);

% The full volume includes every compartment. Approximate curved walls
% with triangles. Refine the equatorial band where the vesicles lie.
record grid=cadmesh(model,h,options(refine_box=[-5.3,-5.2,-1.2,5.3,5.2,1.2,0.48]));
matrix groups=cadgroups(grid,"region");
assert(size(groups,1)==8 && grid.interface_count>0);
assert(abs(grid.measure-model.volume)/model.volume<0.03 && grid.min_quality>0);
display("Compartments and interface triangles",size(groups,1),grid.interface_count);
display("CAD and mesh volumes (um^3)",model.volume,grid.measure);
display("Tetrahedra and minimum quality",grid.cell_count,grid.min_quality);

% A thin equatorial ring marks the cell radius. Omitting the opaque
% exterior from this view lets the internal compartments remain visible.
% This ring is a visual guide and is absent from the volume mesh.
record rim=cadtorus(0,0,0,cell_radius,0.32);
record cutaway=cadunion(rim,inclusions);
figure(1);
clf();
cadplot(cutaway,0.44);
matrix extent=cutaway.bounds;
xlim([extent(1)-0.4,extent(4)+0.4]);
ylim([extent(2)-0.4,extent(5)+0.4]);
zlim([extent(3)-0.4,extent(6)+0.4]);
plotstyle(options(context_visible=false,legend_visible=false,line_width=1.0));
title("Cell compartments");
figcamera(1,1,options(azimuth=-9,elevation=68));
