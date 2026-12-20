% Reconstruct smooth functions from samples, then compare endpoint conditions.
matrix x=[0,1,2,3];
matrix y=[0,1,8,27];
matrix q=[0.5,1.5,2.5];
matrix exact=[0.125,3.375,15.625];

% A not-a-knot cubic spline reproduces this entire cubic polynomial.
matrix result=interp1(x,y,q,"spline");
assert(norm(result-exact,"fro")<1e-12);
assert(abs(interp1([0,1,2],[0,1,0],0.5,"natural")-0.6875)<1e-12);

% The ends of a cycle have matching value and derivatives. Supply both
% endpoints and repeat the value at t=4. Queries can wrap across cycles.
matrix times=[0,1,2,3,4];
matrix periodic_samples=[0,1,0,-1,0];
real a=interp1(times,periodic_samples,0.5,"periodic");
real b=interp1(times,periodic_samples,4.5,"periodic");
real c=interp1(times,periodic_samples,-3.5,"periodic");
assert(abs(a-0.6875)<1e-12);
assert(abs(a-b)<1e-12 && abs(a-c)<1e-12);
real h=1e-5;
real left_slope=-interp1(times,periodic_samples,-h,"periodic")/h;
real right_slope=interp1(times,periodic_samples,h,"periodic")/h;
assert(abs(left_slope-right_slope)<1e-8);
assert(abs(right_slope-1.5)<1e-8);
display("Cubic reconstruction and periodic value",result,a);
