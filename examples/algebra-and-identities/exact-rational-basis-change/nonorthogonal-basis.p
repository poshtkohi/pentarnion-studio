% A rational nonorthogonal basis in the nonassociative cross-product algebra.
algebra Cross = builtin_algebra("lie_so3");
symbolic_matrix basis = symexact([1,1/2,0;0,1,0;0,0,2]);
record changed = symstructure("basis_change", Cross, basis);
assert(changed.execution == "completed");
assert(changed.verification == "exact_residual_verified");
assert(changed.has_value == 1);
symbolic_matrix products = changed.value;

% New basis (a,b,c) = (e1,e2+e1/2,2*e3). Rows are ordered pairs.
% Here (a,b) is row 2, (b,a) is row 4 and (a,c) is row 3.
assert(symzero(products(2,3)-1/2) == "proved");
assert(symzero(products(4,3)+1/2) == "proved");
assert(symzero(products(3,1)-1) == "proved");
assert(symzero(products(3,2)+2) == "proved");

% (a*a)*b is zero and a*(a*b)=a/2-b. Reuse the exact table to compare.
assert(symzero(products(1,1)) == "proved");
assert(symzero(products(1,2)) == "proved");
assert(symzero(products(1,3)) == "proved");
symbolic_matrix nested_product = products(2,3)*[products(3,1);products(3,2);products(3,3)];
assert(symzero(nested_product(1)-1/2) == "proved");
assert(symzero(nested_product(2)+1) == "proved");
mathdisplay(changed);
mathdisplay(nested_product);

% A singular proposal yields failed verification and no transformed table.
record singular_basis = symstructure("basis_change", Cross, symexact([1,2,0;0,0,0;0,0,1]));
assert(singular_basis.verification == "failed_verification");
assert(singular_basis.has_value == 0);
