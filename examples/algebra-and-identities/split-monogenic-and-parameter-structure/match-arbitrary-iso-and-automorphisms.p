% The dimension-four split algebras have different power bases.
algebra Source=import_algebra("two-dual-factors.json");
algebra Shifted=import_algebra("shifted-two-dual-factors.json");
record matched=symstructure("search_isomorphism",Source,Shifted,options(scope="rational_split_monogenic"));
assert(matched.outcome=="certified_isomorphism" && matched.products_verified==16);
assert(matched.coverage=="all_rational_linear_isomorphisms");
assert(symzero(matched.value(1,2)+2)=="proved" && symzero(matched.value(2,2)-1)=="proved");

% Swap the equal local factors and independently rescale their generators.
record exchange=symstructure("search_isomorphism",Source,Source,
    options(scope="rational_split_monogenic",factor_order=[2,1],local_jets=symexactmatrix("[-2;3]")));
assert(exchange.outcome=="certified_isomorphism" && exchange.products_verified==16);
assert(symzero(exchange.value(1,2)-1)=="proved");
mathdisplay(exchange.value);

% A different multiset of local lengths obstructs every rational map.
algebra Unequal=import_algebra("unequal-local-lengths.json");
record rejected=symstructure("search_isomorphism",Source,Unequal,options(scope="rational_split_monogenic"));
assert(rejected.outcome=="no_rational_isomorphism");
assert(rejected.verification=="exact_local_length_obstruction");
display(rejected.data);
