% Radial quadratic flow
% For F=(x²,xy), every nonzero linear form ax+by is a Darboux polynomial with cofactor x. The report presents the x,y basis of the whole family. The ratio y/x is a first integral where x is nonzero.

syms x y real;
F = [x^2;x*y];
record radial = sympoly("planar_darboux_lines",F,[x;y]);
assert(radial.verification=="exact_residual_verified");
assert(symzero(radial.value(1,1)-x)=="proved");
assert(symzero(radial.value(2,1)-y)=="proved");
assert(symzero(radial.value(1,2)-x)=="proved");
assert(symzero(radial.value(2,2)-x)=="proved");
mathdisplay(radial);
record ratio = sympoly("verify_rational_integral",F,[x;y],options(rhs=[y;x]));
assert(ratio.verification=="exact_residual_verified");
mathdisplay(ratio);

% Exact slopes that are not coordinate axes
% The slope cubic in the chart y=s*x has the three rational roots −2, 1/3, and 1. This recovers y+2*x, y−x/3, and y−x, with one exact cofactor per row.

G = [y^2;(-2*y^2+7*x*y-2*x^2)/3];
record directions = sympoly("planar_darboux_lines",G,[x;y]);
assert(symzero(directions.value(1,1)-(y+2*x))=="proved");
assert(symzero(directions.value(2,1)-(y-x/3))=="proved");
assert(symzero(directions.value(3,1)-(y-x))=="proved");
mathdisplay(directions);

% Opposing cofactors and the vertical direction
% In F=(x²,−xy), x=0 supplies the projective direction missing from the finite slope chart. The cofactors x and −x cancel in the product xy, so it is a first integral of degree two.

H = [x^2;-x*y];
record balanced = sympoly("planar_darboux_lines",H,[x;y],options(integral_degree=2));
assert(symzero(balanced.value(1,1)-x)=="proved");
assert(symzero(balanced.value(2,1)-y)=="proved");
mathdisplay(balanced);
record product_identity = sympoly("verify_rational_integral",H,[x;y],options(rhs=[x*y;symexact(1)]));
assert(product_identity.verification=="exact_residual_verified");

% A cubic integral with no rational linear directions
% For F=(y²,2x²), the irreducible slope polynomial s³−2 yields the homogeneous Darboux factor y³−2*x³. Its cofactor vanishes. The exact search recovers this integral through its rational factor rather than its individual real or complex slopes.

G_cubic = [y^2;2*x^2];
record irreducible = sympoly("planar_darboux_lines",G_cubic,[x;y],options(integral_degree=3));
assert(irreducible.verification=="exact_residual_verified");
mathdisplay(irreducible);
record cubic_identity = sympoly("verify_rational_integral",G_cubic,[x;y],options(rhs=[y^3-2*x^3;symexact(1)]));
assert(cubic_identity.verification=="exact_residual_verified");
