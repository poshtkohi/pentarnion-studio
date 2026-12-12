% Pull both hexahedra using common global vertex numbers.
matrix corners=[0,0,0;1,0,0;1,1,0;0,1,0;0,0,1;1,0,1;1,1,1;0,1,1;
                2,0,0;2,1,0;2,0,1;2,1,1];
matrix hexes=[1,2,3,4,5,6,7,8;3,10,9,2,7,12,11,6];
record hex_split=tetrahedralize_volume(corners,hexes);
assert(size(hex_split.tetrahedra,1)==12);
assert(hex_split.cell_volume(1)==1 && hex_split.cell_volume(2)==1);
assert(hex_split.parent_cells(6)==1 && hex_split.parent_cells(7)==2);
native function real no_source(real x,real y,real z) {return 0.0;}
record field_solution=femsolve3(hex_split.vertices,hex_split.tetrahedra,@no_source,options(order=2,dirichlet=1));
assert(norm(field_solution.dof_values-1)<1e-9);

matrix prism_vertices=[0,0,0;1,0,0;0,1,0;0,0,1;1,0,1;0,1,1];
record prism_split=tetrahedralize_volume(prism_vertices,[1,2,3,4,5,6]);
assert(size(prism_split.tetrahedra,1)==3 && prism_split.cell_volume(1)==0.5);

matrix pyramid_vertices=[0,0,0;1,0,0;1,1,0;0,1,0;0.5,0.5,1];
record pyramid_split=tetrahedralize_volume(pyramid_vertices,[1,2,3,4,5]);
assert(size(pyramid_split.tetrahedra,1)==2 && abs(pyramid_split.cell_volume(1)-1/3)<1e-15);
display("Converted volumes",hex_split.cell_volume,prism_split.cell_volume,pyramid_split.cell_volume);
