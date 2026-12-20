% 2D samples of f(x,y)=2*x+3*y. Rows index y, columns index x.
matrix x=[0,1,2];
matrix y=[0,2];
matrix values=[0,2,4;6,8,10];

% Paired queries have the same shape. A scalar query broadcasts over a matrix.
matrix paired=interp2(x,y,values,[0.5,1.5],[1,0]);
assert(norm(paired-[4,3],"fro")<1e-12);
matrix slice=interp2(x,y,values,[0,1,2],1);
assert(norm(slice-[3,5,7],"fro")<1e-12);
assert(interp2(x,y,values,0.3,0.8,"nearest")==0);

% A 3D grid with f(x,y,z)=x+2*y+4*z. Consecutive rows traverse y
% before the next z plane, while the first axis changes within a row.
matrix grid_axis=[0,1];
matrix volume=[0,1;2,3;4,5;6,7];
real at_point=interp3(grid_axis,grid_axis,grid_axis,volume,0.2,0.3,0.4);
assert(abs(at_point-2.4)<1e-12);
matrix along_z=interp3(grid_axis,grid_axis,grid_axis,volume,0.2,0.3,[0,0.5,1]);
assert(norm(along_z-[0.8,2.8,4.8],"fro")<1e-12);
display("Affine plane and volume",paired,at_point);
