% Certified sensitivity of x'=x^2 to its initial condition.
syms x y a b c d t real;
record quadratic=sympoly("certify_nonlinear_flow",x^2,x,
    options(initial=symexactmatrix("[1,11/10]"),time=rational("1/10"),variational=1));
assert(quadratic.outcome=="enclosed" && quadratic.variational_verified==1);
mathdisplay(quadratic.variation);

% The six-state system has one off-diagonal sensitivity.
record shear=sympoly("certify_nonlinear_flow",[y^2;0;0;0;0;0],[x;y;a;b;c;d],
    options(initial=symexact([1;2;0;0;0;0]),time=rational("1/4"),variational=1));
assert(shear.state_count==6 && shear.variational_verified==1);
mathdisplay(shear.variation);

% A time-dependent field certified backward from t=1.
record backward=sympoly("certify_nonlinear_flow",t*x^2,[x;t],
    options(initial=symexact(1),t0=1,time=rational("-1/4"),non_autonomous=1,variational=1));
assert(backward.outcome=="enclosed" && backward.variational_verified==1);
mathdisplay(backward.variation);
