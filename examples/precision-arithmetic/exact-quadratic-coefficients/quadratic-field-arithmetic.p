% Exact arithmetic, dense linear systems and polynomial division over Q(sqrt(d)).
use_algebra("A_gamma",gamma=1);
syms r x real;

record arithmetic=sympoly("quadratic_field",[1/(1+r);r^2-2;sqrt(8)+r],r,
    options(radicand="2",embedding="positive_real"));
assert(arithmetic.evidence=="exact_identity_checked");
assert(symzero(arithmetic.value(1,1)+1)=="proved");
assert(symzero(arithmetic.value(1,2)-1)=="proved");
assert(symzero(arithmetic.value(3,2)-3)=="proved");
display("Exact coefficient pairs in the basis (1, r), r = sqrt(2)");
mathdisplay(arithmetic);

record other_embedding=sympoly("quadratic_field",[sqrt(8)+r;r^2],r,
    options(radicand="2",embedding="negative_real"));
assert(symzero(other_embedding.value(1,2)+1)=="proved");
display("The same principal radical with r = -sqrt(2)");
mathdisplay(other_embedding);

record imaginary=sympoly("quadratic_field",[r^2;1/(1+r)],r,
    options(radicand="-3",embedding="negative_imaginary"));
assert(symzero(imaginary.value(1,1)+3)=="proved");
assert(symzero(imaginary.value(2,1)-symexact("1/4"))=="proved");
assert(symzero(imaginary.value(2,2)+symexact("1/4"))=="proved");
display("Exact rational coefficient pairs with r = -I*sqrt(3)");
mathdisplay(imaginary);

record solved=sympoly("quadratic_linsolve",[1,r;r,1],r,
    options(radicand="2",embedding="positive_real",dimension=2,rhs=symexact([1;0])));
assert(symzero(solved.value(1,1)+1)=="proved");
assert(symzero(solved.value(2,2)-1)=="proved");
display("Solve [1,r;r,1] * u = [1;0]");
mathdisplay(solved);

record factors=sympoly("quadratic_polydivide",x^2-2,[r;x],
    options(radicand="2",embedding="positive_real",rhs=x-r));
assert(symzero(factors.value(1,2)-1)=="proved");
assert(symzero(factors.value(2,1)-1)=="proved");
assert(symzero(factors.value(1,3)+factors.value(1,4)+factors.value(2,3)+factors.value(2,4))=="proved");
display("Ascending degree rows, two quotient columns followed by two remainder columns");
mathdisplay(factors);

% At gamma=1, the exact table gives i*j = r/2 * (k+ell).
pentarnion typed_i=i+0*r;
pentarnion typed_j=j+0*r;
pentarnion ordered_product=typed_i*typed_j;
symbolic_matrix source_coordinates=symcomponents(ordered_product);
record projected=sympoly("quadratic_field",source_coordinates,r,
    options(radicand="2",embedding="positive_real"));
assert(symzero(projected.value(4,2)-symexact("1/2"))=="proved");
assert(symzero(projected.value(5,2)-symexact("1/2"))=="proved");
display("Exact coordinates of the ordered Pentarnion product i*j, gamma=1");
mathdisplay(projected);
