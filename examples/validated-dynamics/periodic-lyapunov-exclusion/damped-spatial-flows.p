syms x y z real;

% Damped nonlinear oscillator coupled to an independently damped coordinate.
symbolic_matrix field=[y;-x-x^3-y;-(1+x^2)*z];
symbolic energy=x^2/2+x^4/4+y^2/2+z^2/2;
record all_space=sympoly("exclude_periodic_lyapunov",field,[x;y;z],options(observable=energy));
assert(all_space.orbit_excluded==1 && all_space.sign_certificate_verified==1);
assert(all_space.zero_set_stationarity_verified==1 && all_space.prolongation_rounds>=1);
mathdisplay(all_space.value);

% The damping term vanishes on the two faces x = +/-1.
symbolic_matrix boxed_field=[y;-x-(1-x^2)*y;-z];
record box=sympoly("exclude_periodic_lyapunov",boxed_field,[x;y;z],
    options(observable=(x^2+y^2+z^2)/2,lower=symexactmatrix("[-1;-2;-2]"),upper=symexactmatrix("[1;2;2]"),
            squares=[1,1,y;1,0,z],max_rounds=6));
assert(box.orbit_excluded==1);
display(box.outcome);
