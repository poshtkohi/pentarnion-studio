% A smaller box lies entirely inside a unit cube. Fragmentation keeps both materials.
record enclosure=cadbox(0,0,0,1,1,1);
record core=cadbox(0.25,0.25,0.25,0.5,0.5,0.5);
record assembly=cadfragment(enclosure,core);
assert(assembly.solids==2 && abs(assembly.volume-1)<1e-8);

% Exterior faces carry boundary conditions. Internal faces separate two regions.
record partition=cadmesh(assembly,0.18);
assert(partition.interface_count>0 && partition.boundary_count>0);
assert(size(partition.interfaces,2)==4 && size(partition.regions,1)==partition.cell_count);
assert(abs(partition.measure-1)<1e-8);

% Discover tags from this mesh, then map them to application-specific IDs.
% The numbers identify regions. Material properties are assigned separately.
matrix domains=cadgroups(partition,"region");
assert(size(domains,1)==2);
display("Regions and spatial bounds",domains);
real group_a=domains(1,1);
real group_b=domains(2,1);
record grouped=cadmesh(assembly,0.18,options(region_map=[group_a,101;group_b,102]));
matrix named_groups=cadgroups(grouped,"region");
assert(named_groups(1,1)+named_groups(2,1)==203);
display("Exterior and interface triangles",grouped.boundary_count,grouped.interface_count);
display("Region tags",group_a,group_b,"mapped to",101,102);
figure(1);
clf();
cadplot(grouped);
title("Exterior of the partitioned cube");
