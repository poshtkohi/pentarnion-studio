% A mixed rational and quadratic product in two rational coordinate systems.
algebra Source=import_algebra("rational-times-square-root-two.json");
algebra Shifted=import_algebra("shifted-square-root-eight.json");
record fit=symstructure("search_isomorphism",Source,Shifted,options(scope="rational_quadratic_etale"));
assert(fit.outcome=="certified_isomorphism" && fit.products_verified==9);
assert(fit.coverage=="all_rational_linear_isomorphisms");
assert(symzero(2*fit.value(1,2)+1)=="proved" && symzero(2*fit.value(2,2)-1)=="proved");
mathdisplay(fit.value);

% Conjugation fixes the rational factor and negates the centered quadratic generator.
record conjugation=symstructure("search_isomorphism",Source,Source,
    options(scope="rational_quadratic_etale",conjugate_factors=[0,1]));
assert(conjugation.outcome=="certified_isomorphism" && conjugation.products_verified==9);
assert(symzero(conjugation.value(2,2)+1)=="proved");
mathdisplay(conjugation.value);

algebra Other=import_algebra("rational-times-square-root-three.json");
record rejected=symstructure("search_isomorphism",Source,Other,
    options(scope="rational_quadratic_etale"));
assert(rejected.outcome=="no_rational_isomorphism");
assert(rejected.verification=="exact_residue_field_obstruction");
display(rejected.data);
