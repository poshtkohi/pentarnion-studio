% The equations are a generalized Hopf family in a nonlinear shear of the plane.
syms x y mu nu real;
symbolic v=y-x*x;
symbolic rho=x*x+v*v;
symbolic drift=mu+nu*rho-rho*rho;
symbolic f=drift*x-v;
symbolic g=drift*v+x+2*x*f;
record focus=sympoly("certify_generalized_hopf",[f;g],[x;y],
    options(mode="focus",parameters=[mu;nu],parameter_point=symexactmatrix("[0;0]")));
assert(focus.hopf_certified==1 && focus.outcome=="verified");
assert(symzero(focus.value(2))=="proved");
assert(symzero(focus.value(3)+2)=="proved");
assert(symzero(focus.value(4)-2)=="proved");
display(focus.text);
