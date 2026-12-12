% The Airy right factor has a constant Wronskian and no nonzero rational solution.
syms x real;
symbolic_matrix L=[-x^2-x;-2;1;0;1];
record airy_factor=sympoly("operator_factor",L,x,options(search="exterior_power",factor_order=2,degree=3));
assert(airy_factor.outcome=="exact_factor" && airy_factor.right_order==2);
assert(airy_factor.exterior_dimension==6 && airy_factor.exterior_kernel_dimension>=1);
assert(symzero(airy_factor.right_factor(1)+x)=="proved");
assert(symzero(airy_factor.right_factor(2))=="proved");
assert(symzero(airy_factor.right_factor(3)-1)=="proved");
mathdisplay(airy_factor.right_factor);

% The Wronskian of the gauged factor has logarithmic derivative 2*x.
symbolic_matrix M=[x^2+x-2;x^2-3*x-3;1-2*x;1];
record twist=sympoly("operator_factor",M,x,
    options(search="exterior_power",factor_order=2,degree=3,logarithmic_rate=2*x));
assert(twist.outcome=="exact_factor" && twist.right_order==2);
assert(symzero(twist.right_factor(1)-x^2+x+1)=="proved");
assert(symzero(twist.right_factor(2)+2*x)=="proved");
mathdisplay(twist.right_factor);

% Exact Plucker equations resolve the two-dimensional determining space.
symbolic_matrix N=symexact([6;0;-5;0;1]);
record split=sympoly("operator_factor",N,x,options(search="exterior_power",factor_order=2,degree=0));
assert(split.outcome=="exact_factor" && split.exterior_kernel_dimension==2);
assert(symzero((split.right_factor(1)+2)*(split.right_factor(1)+3))=="proved");
