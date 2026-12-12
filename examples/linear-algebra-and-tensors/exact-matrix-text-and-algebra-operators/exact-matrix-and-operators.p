use_algebra("A_gamma", gamma=1);

% Decimal and integer entries enter the exact workflow without binary64.
symbolic_matrix A=symexactmatrix("[9007199254740993,1/3;0.1000000000000000000000000001,2^512+1]");
assert(symzero(A(1,1)-symexact("9007199254740992")-1)=="proved");
assert(symzero(A(2,1)-symexact("1/10")-symexact("1e-28"))=="proved");
assert(symzero(A(2,2)-symexact("2^512")-1)=="proved");
mathdisplay(A);

% The two matrix columns encode distinct ordered Pentarnion products.
p=symfromcomponents(symexactmatrix("[0;1;0;0;0]"));
q=symfromcomponents(symexactmatrix("[0;0;1;0;0]"));
symbolic_matrix L=symoperator(p,"left");
symbolic_matrix R=symoperator(p,"right");
symbolic_matrix lq=L*symcomponents(q);
symbolic_matrix rq=R*symcomponents(q);
symbolic_matrix direct_left=symcomponents(p*q);
symbolic_matrix direct_right=symcomponents(q*p);
assert(symzero(lq(4)-direct_left(4))=="proved");
assert(symzero(rq(4)-direct_right(4))=="proved");
assert(symzero(lq(5)-direct_left(5))=="proved");
assert(symzero(rq(5)-direct_right(5))=="proved");
assert(symzero((lq(4)-rq(4))^2-2)=="proved");
mathdisplay(lq);
mathdisplay(rq);

% In a rational algebra, pass the ordered operator to exact matrix analysis.
algebra H=builtin_algebra("quaternion");
u=symfromcomponents(symexactmatrix("[1;1;0;0]"),H);
v=symfromcomponents(symexactmatrix("[0;0;1;0]"),H);
record recovered=symadvanced("exact_matrix",symoperator(u,"left"),options(rhs=symcomponents(u*v)));
assert(recovered.solution_kind=="unique");
symbolic_matrix exact_vector=recovered.particular;
w=symfromcomponents(exact_vector,H);
symbolic_matrix residual=symcomponents(u*w-u*v);
assert(symzero(residual(1))=="proved" && symzero(residual(2))=="proved");
assert(symzero(residual(3))=="proved" && symzero(residual(4))=="proved");
mathdisplay(exact_vector);
