% Interpolate f(x,y,z,w)=x+2*y+4*z+8*w from a 4D sampled field.
% The first axis varies fastest, the fourth axis slowest.
matrix grid_axis=[0,1];
matrix values=[0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15];
matrix queries=[0.25,0.5,0.75,0.125;0.5,0.5,0.5,0.5;1,1,1,1];
matrix expected=[5.25;7.5;15];
matrix result=interpnd((grid_axis,grid_axis,grid_axis,grid_axis),values,queries);
assert(norm(result-expected,"fro")<1e-12);

% Separable cubic interpolation reproduces sums of cubic polynomials on
% a rectangular 2D grid with at least four samples along each axis.
matrix x=[0,1,2,3];
matrix cubes=[0,1,8,27;1,2,9,28;8,9,16,35;27,28,35,54];
real cubic_value=interp2(x,x,cubes,0.5,1.5,"spline");
assert(abs(cubic_value-3.5)<1e-12);
display("4D affine samples and separable cubic value",result,cubic_value);
