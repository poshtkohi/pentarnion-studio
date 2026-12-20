% Scattered samples of the affine field f(x,y)=1+2*x+3*y.
matrix points=[0,0;1,0;0,1];
matrix values=[1;3;4];
matrix queries=[0.25,0.5;0.4,0.2;0,0];
matrix result=scatteredinterp(points,values,queries,"linear");
assert(norm(result-[3;2.4;1],"fro")<1e-12);

% Delaunay linear interpolation is restricted to the convex hull by default.
% Here the exterior query is allowed to return the nearest observed value.
matrix outside=scatteredinterp(points,values,[1.4,0.1],"linear","nearest");
assert(abs(outside(1)-3)<1e-12);

% Test an affine field f(x,y,z)=1+2*x+3*y+4*z over a tetrahedron.
matrix tetrahedron=[0,0,0;1,0,0;0,1,0;0,0,1];
matrix observations=[1;3;4;5];
matrix volume=scatteredinterp(tetrahedron,observations,[0.1,0.2,0.3],"linear");
assert(abs(volume(1)-3)<1e-12);
display("Scattered linear interpolation",result,volume);
