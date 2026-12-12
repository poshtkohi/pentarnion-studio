% Compare dual numbers in the usual basis with a table in the shifted basis.
use_algebra("A_gamma",gamma=1);
algebra Dual=builtin_algebra("dual");
algebra Shifted=import_algebra("shifted-dual-table.json");
symbolic_matrix T=symexactmatrix("[1,-1;0,1]");
record iso=symstructure("verify_isomorphism",Dual,Shifted,T);
assert(iso.has_value==1);
assert(iso.outcome=="certified_isomorphism");
assert(iso.products_verified==4);
assert(iso.unit_check=="both_declared_units_checked");
assert(symzero(iso.inverse(1,2)-1)=="proved");
display(iso.text);
mathdisplay(iso.inverse);

% An invertible change of coordinates can still fail multiplication.
record bad=symstructure("verify_isomorphism",Dual,Shifted,symexactmatrix("[1,0;0,1]"));
assert(bad.invertible==1);
assert(bad.has_value==0);
assert(bad.outcome=="candidate_not_multiplicative");
assert(bad.first_failed_left==2);
assert(bad.first_failed_right==2);
assert(symzero(bad.witness(1,1)-1)=="proved");
assert(symzero(bad.witness(2,1)+2)=="proved");
mathdisplay(bad.witness);
