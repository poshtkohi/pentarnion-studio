% Discover a noncircular periodic orbit from a radius bracket on the section.
syms x y real;
symbolic modulation=1-x^2-y^2+(x^2-y^2)/2;
record result=sympoly("discover_periodic_orbit",[x*modulation-y;y*modulation+x],[x;y],
    options(inner_radius="11/10",outer_radius="6/5"));
assert(result.orbit_exists==1 && result.unique_on_section==1);
assert(result.stability=="hyperbolic_attractor" && result.direction=="ccw");

% With angular speed one, u=1/r^2 solves u'=-2*u+2-cos(2*t).
% Its periodic solution has u(0)=3/4, so r(0)=2/sqrt(3).
% The radius later leaves the original section bracket.
real exact_radius=2/sqrt(3);
real exact_period=2*acos(-1);
assert(result.has_binary64_radius==1 && result.radius_lower<=exact_radius && result.radius_upper>=exact_radius);
assert(result.has_binary64_period==1 && result.period_lower<=exact_period && result.period_upper>=exact_period);
display(result.text);
display([result.radius_lower,result.radius_upper;result.period_lower,result.period_upper]);
