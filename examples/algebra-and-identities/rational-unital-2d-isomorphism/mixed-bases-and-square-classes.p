% Classify the same algebra in two non-signed bases.
algebra Standard=import_algebra("standard-square-root-two.json");
algebra Mixed=import_algebra("mixed-square-root-two.json");
record fit=symstructure("search_isomorphism",Standard,Mixed,options(scope="rational_unital_2d"));
assert(fit.outcome=="certified_isomorphism" && fit.products_verified==4);
assert(fit.coverage=="all_rational_linear_isomorphisms");
assert(symzero(2*fit.value(1,1)-1)=="proved");
assert(symzero(2*fit.value(2,2)+1)=="proved");
mathdisplay(fit.value);
display(fit.data);

% The complex table has a negative trace-zero square.
algebra ComplexTable=builtin_algebra("complex");
record disjoint=symstructure("search_isomorphism",Standard,ComplexTable,options(scope="rational_unital_2d"));
assert(disjoint.outcome=="no_rational_isomorphism");
assert(disjoint.verification=="exact_square_class_obstruction");
display(disjoint.data);
