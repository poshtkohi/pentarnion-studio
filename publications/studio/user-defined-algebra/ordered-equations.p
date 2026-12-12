% Solve u*x = v/3 and x*u = v/3 in the ordered basis (1,u,v).
% The JSON file defines the algebra A by its basis products. The basis
% element named "one" is the two-sided identity. Among products of u and v,
% only u*v = v is nonzero. Thus u*u = v*u = v*v = 0.
algebra A = import_algebra("ordered-product-table.json");
%
% The coordinate column [a;c;d] represents a*1 + c*u + d*v. Parsing the
% column from text with symexactmatrix keeps 1/3 as a rational number.
% symfromcomponents attaches the basis and multiplication table of A to
% that column, so the resulting element can be multiplied in A.
symbolic_element u = symfromcomponents(symexactmatrix("[0;1;0]"), A);
symbolic_element b = symfromcomponents(symexactmatrix("[0;0;1/3]"), A);
%
% The operation name specifies the side on which the known multiplier acts.
% If x = a*1 + c*u + d*v, left multiplication gives u*x = a*u + d*v.
% Right multiplication gives x*u = a*u because v*u = 0. Both calls use
% the same multiplier u and the same target b = v/3.
record left  = symstructure("solve_left",  A, options(multiplier=u, rhs=b));
record right = symstructure("solve_right", A, options(multiplier=u, rhs=b));

% For u*x = v/3 the scalar coefficient a must be zero and d must be 1/3.
% The coefficient c is free, giving the affine line x = v/3 + c*u.
% left.value contains one particular solution in coordinates. Each column
% of left.nullspace gives a direction along which the image stays fixed.
% Here nullity one means a single column spans the full kernel.
assert(left.has_solution == 1 && left.solve_kind == "affine_family" && left.nullity == 1);
symbolic_element particular = symfromcomponents(left.value, A);
symbolic_element direction = symfromcomponents(left.nullspace, A);
% The first assertion identifies the returned representative and direction.
% The second applies the original product to each. symzero tests whether
% all coordinates of the resulting difference vanish exactly.
assert(symzero(particular - b) == "proved" && symzero(direction - u) == "proved");
assert(symzero(u*particular - b) == "proved" && symzero(u*direction) == "proved");

% Every x*u is a multiple of u. The image therefore has rank one and
% cannot contain v/3. The returned witness is a row acting on coordinate
% columns. In this basis the row [0,0,1] extracts the v coefficient.
assert(right.has_solution == 0 && right.solve_kind == "inconsistent" && right.rank == 1);
symbolic_matrix witness = right.left_witness;
% right.operator_matrix takes the column of x to the column of x*u.
% A zero row product proves the witness vanishes on every such image.
assert(symzero(witness*right.operator_matrix) == "proved");
% On the target column, the same row gives 1/3. A solution would make
% these two pairings equal. Compute the 1-by-1 matrix product explicitly
% and compare its entry with the solver's certificate and the exact 1/3.
symbolic_matrix pairing = witness*symcomponents(b);
assert(symzero(pairing(1,1) - right.witness_pairing) == "proved");
assert(symzero(right.witness_pairing - rational("1/3")) == "proved");

% Read the first two printed columns as the base point and direction of
% the solution line. The last two quantities give the witness row and its
% pairing with the target. symtext preserves the rational entries in print.
display("u*x = v/3:", left.solve_kind);
display("Particular column (1,u,v):", symtext(left.value));
display("Nullspace column (1,u,v):", symtext(left.nullspace));
display("x*u = v/3:", right.solve_kind);
display("Left-nullspace witness:", symtext(witness));
display("Pairing with v/3:", symtext(right.witness_pairing));
