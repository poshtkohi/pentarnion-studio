% Cover a bounded section and period box for a coupled rational field.
syms x y z real;
symbolic q=z-x^2+y^2;
symbolic g=(1-x^2-y^2)/8;
symbolic f=x*g-y+q/32;
symbolic h=y*g+x;
symbolic_matrix field=[f;h;2*x*f-2*y*h-q/2];
symbolic_matrix normal=symexact([0;64;1]);
% These boxes constrain x, z and the period; y is determined by 64*y+z=1.
symbolic_matrix lo=[symexact("99999999/100000000");symexact("99999999/100000000");symexact("628318530/100000000")];
symbolic_matrix hi=[symexact("100000002/100000000");symexact("100000002/100000000");symexact("628318533/100000000")];
record found=sympoly("search_spatial_orbits",field,[x;y;z],options(
    section=normal,offset=1,lower=lo,upper=hi,segments=8,pieces=16,order=8,least_period=1));
assert(found.coverage_complete==1 && found.root_count==1 && found.least_period_verified_count==1);
display(found.text);

% Exercise subdivision. The first coordinate translates, so no return is possible.
symbolic_matrix drift=[symexact(1);symexact(0);symexact(0)];
record excluded=sympoly("search_spatial_orbits",drift,[x;y;z],options(
    section=symexact([0;1;0]),lower=symexact([0;0;1]),
    upper=[symexact(4);symexact("1/100");symexact(2)],segments=2,pieces=4,max_boxes=63));
assert(excluded.coverage_complete==1 && excluded.root_count==0 && excluded.excluded_boxes>1);
display(excluded.text);
