% Factor a sparse polynomial with exact rational content and repeated factors.
syms x y z real;
p = (-5/6)*(x+y)^3*(x*y+z)^2*(y+z);
record factored=sympoly("factor",p,[x;y;z]);
assert(factored.factor_count==3);
assert(factored.evidence=="exact_factor_product_checked");
assert(symzero(factored.unit+symexact("5/6"))=="proved");
assert(symzero(factored.multiplicities(3,1)-3)=="proved");
reconstructed = factored.unit*factored.value(1,1)*factored.value(2,1)^2*factored.value(3,1)^3;
assert(symzero(symexpand(reconstructed-p))=="proved");
mathdisplay(factored);

% The square-free decomposition groups distinct bases of the same multiplicity.
record square_free=sympoly("squarefree",(x+y)^2*(x-y)^2,[x;y]);
assert(square_free.factor_count==1);
assert(symzero(square_free.value(1,1)-(x^2-y^2))=="proved");
assert(symzero(square_free.multiplicities(1,1)-2)=="proved");
mathdisplay(square_free);

% Common rational factors can be reused directly in other exact calculations.
record common=sympoly("gcd",(x+y)*(x+z),[x;y;z],options(rhs=(x+y)*(y+z)));
assert(symzero(common.value-(x+y))=="proved");
mathdisplay(common);

