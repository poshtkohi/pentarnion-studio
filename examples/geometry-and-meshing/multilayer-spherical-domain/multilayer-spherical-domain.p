% A core and two coatings. Mesh the intact body, then reveal its interior
% with a separate stepped cutaway. All CAD lengths are in mm.
% a, b and c are the interfaces and outer radius, measured from the origin.
real a=2.0;
real b=3.5;
real c=5.0;
real pi=acos(-1);
assert(0<a && a<b && b<c);
record core=cadsphere(0,0,0,a);
record jacket=cadsphere(0,0,0,b);
record outside=cadsphere(0,0,0,c);

% In the full sphere, each interface belongs to two adjacent regions.
record intact=cadfragment(cadfragment(outside,jacket),core);
real full_volume=(4*pi/3)*c^3;
assert(intact.solids==3 && abs(intact.volume/full_volume-1)<1e-8);
record grid=cadmesh(intact,0.16*c);
matrix regions=cadgroups(grid,"region");
matrix shared=cadgroups(grid,"interface");
assert(size(regions,1)==3 && size(shared,1)==2 && grid.interface_count>0);
assert(grid.min_quality>0 && abs(grid.measure/full_volume-1)<0.03);
display("Intact CAD and mesh volumes (mm^3)",intact.volume,grid.measure);
display("Tetrahedra and minimum quality",grid.cell_count,grid.min_quality);
display("Shared interface triangle count",grid.interface_count);

% Form disjoint layers first. A single cut through overlapping balls would
% split the core into extra pieces when the solids are partitioned.
record middle_shell=caddifference(jacket,core);
record outer_shell=caddifference(outside,jacket);
real reach=1.2*c;
record half_space=cadbox(-reach,0,-reach,2*reach,reach,2*reach);
record quadrant=cadbox(0,0,-reach,reach,reach,2*reach);
record outer_part=caddifference(outer_shell,half_space);
record middle_part=caddifference(middle_shell,quadrant);
record layers=cadfragment(cadfragment(outer_part,middle_part),core);

% Half of the outside shell and three quarters of the middle shell remain.
real volume_expected=(4*pi/3)*(a^3+0.75*(b^3-a^3)+0.5*(c^3-b^3));
assert(layers.solids==3 && abs(layers.volume/volume_expected-1)<1e-8);
record cutaway=cadmesh(layers,0.16*c);
assert(cutaway.min_quality>0 && abs(cutaway.measure/layers.volume-1)<0.03);
display("Cutaway CAD and mesh volumes (mm^3)",layers.volume,cutaway.measure);

% For the intact, uncut sphere, steady radial heat flow crosses two
% resistances in series. Convert inverse mm to inverse m with a factor of 1000.
real k_middle=0.5;  % conductivity in W/(m K)
real k_outer=2.0;
real power_w=0.1;
real outer_kelvin=293.15;
real r_middle=1000*(1/a-1/b)/(4*pi*k_middle);
real r_outer=1000*(1/b-1/c)/(4*pi*k_outer);
real core_surface_kelvin=outer_kelvin+power_w*(r_middle+r_outer);
assert(core_surface_kelvin>outer_kelvin);
display("Intact shell resistances (K/W)",r_middle,r_outer);
display("Intact core surface temperature (K)",core_surface_kelvin);

figure(1);
clf();
cadplot(cutaway);
plotstyle(options(context_visible=false,legend_visible=false,line_width=1.1));
title("Concentric shell cutaway");
figcamera(1,1,options(azimuth=-61,elevation=24));
