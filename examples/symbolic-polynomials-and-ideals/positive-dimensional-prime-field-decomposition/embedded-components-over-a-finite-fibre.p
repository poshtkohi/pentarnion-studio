% A finite GF(2) factor with a quadratic residue field joins an embedded coordinate prime.
syms x u y z real;
record product=sympoly("modular_primary_decompose",[(u^2+u+1)^2;x^2*y;x*y^2],[x;u;y;z],options(prime=2));
assert(product.complete==1 && product.component_count==3);
assert(product.decomposition_method=="finite_fibre_monomial_product");
assert(product.krull_dimension==2 && product.fibre_dimension==4 && product.fibre_radical_dimension==2);
mathdisplay(product.value);
mathdisplay(product.radical_components);

% In characteristic two the mixed term cancels before the monomial proof.
record factors=sympoly("modular_primary_decompose",
    [((x+y)^2+y^2)*y;x*y^2],[x;y;z],options(prime=2));
assert(factors.complete==1 && factors.component_count==3 && factors.krull_dimension==2);
assert(factors.decomposition_method=="monomial_intersection");
mathdisplay(factors.radical_components);
