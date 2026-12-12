% Discover a spatial orbit in a coupled rational polynomial field.
syms x y z real;
symbolic q=z-x^2+y^2;
symbolic g=(1-x^2-y^2)/8;
symbolic f=x*g-y+q/32;
symbolic h=y*g+x;
symbolic_matrix field=[f;h;2*x*f-2*y*h-q/2];

% x and z are free section coordinates. The equation of the section is 64*y+z=1.
symbolic_matrix lo=[symexact("9998/10000");symexact("9998/10000");symexact("62831/10000")];
symbolic_matrix hi=[symexact("10002/10000");symexact("10002/10000");symexact("62833/10000")];
symbolic_matrix section=symexact([0;64;1]);
record certificate=sympoly("discover_spatial_orbit",field,[x;y;z],
    options(section=section,offset=1,lower=lo,upper=hi,node_radius="1/5000",
    segments=8,pieces=12,order=5));

assert(certificate.orbit_exists==1 && certificate.section_transverse==1);
assert(certificate.unique_in_shooting_box==1 && certificate.has_binary64_period==1);
% Independently, q=0 and x^2+y^2=1 give the nonplanar orbit (cos(t),sin(t),cos(2*t)).
% This identity is an analytical check. It is not supplied to the discovery procedure.
real period=2*acos(-1);
assert(certificate.period_lower<=period && certificate.period_upper>=period);
display(certificate.text);
display([certificate.period_lower,certificate.period_upper]);
