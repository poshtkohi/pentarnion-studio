% Three bases for the same rational algebra. Two differ by a sign.
algebra A=import_algebra("signed-basis-table.json");
algebra B=import_algebra("reversed-signed-basis-table.json");
algebra Shifted=import_algebra("shifted-basis-table.json");
record fitted=symstructure("search_isomorphism",A,B,options(scope="signed_permutation"));
assert(fitted.outcome=="certified_isomorphism" && fitted.products_verified==4);
assert(fitted.unit_check=="both_declared_units_checked");
assert(symzero(fitted.value(2,2)+1)=="proved");
mathdisplay(fitted.value);

record incomplete=symstructure("search_isomorphism",A,B,options(scope="signed_permutation",max_nodes=1));
assert(incomplete.execution=="partial" && incomplete.outcome=="search_limit");

record exhausted=symstructure("search_isomorphism",A,Shifted,options(scope="signed_permutation"));
assert(exhausted.outcome=="no_signed_permutation_isomorphism");
assert(exhausted.verification=="exact_finite_search_exhausted");

% The alternative basis uses a shift. Verify its separate linear map.
record shifted=symstructure("verify_isomorphism",A,Shifted,symexactmatrix("[1,-1;0,1]"));
assert(shifted.outcome=="certified_isomorphism");
mathdisplay(shifted.value);
