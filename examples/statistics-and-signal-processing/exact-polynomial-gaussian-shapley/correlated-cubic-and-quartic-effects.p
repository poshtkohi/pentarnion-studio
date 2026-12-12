syms x y real;
symbolic_matrix correlated_covariance=symexactmatrix("[1,1/2;1/2,1]");
record cubic=sympoly("shapley_gaussian_polynomial",x^3,[x;y],
    options(covariance=correlated_covariance));
assert(cubic.has_effects==1 && cubic.subsets_evaluated==4);
assert(symtruth(sympredicate("eq",cubic.response_variance-15))=="true");
assert(symtruth(sympredicate("eq",64*cubic.effects(1)-59))=="true");
assert(symtruth(sympredicate("eq",64*cubic.effects(2)-5))=="true");
mathdisplay(cubic.effects);

symbolic_matrix independent_covariance=symexactmatrix("[1,0;0,1]");
record interaction=sympoly("shapley_gaussian_polynomial",x^2*y^2,[x;y],
    options(covariance=independent_covariance));
assert(symtruth(sympredicate("eq",interaction.response_variance-8))=="true");
assert(symtruth(sympredicate("eq",2*interaction.effects(1)-1))=="true");
assert(symtruth(sympredicate("eq",2*interaction.effects(2)-1))=="true");
mathdisplay(interaction.variance_contributions);
