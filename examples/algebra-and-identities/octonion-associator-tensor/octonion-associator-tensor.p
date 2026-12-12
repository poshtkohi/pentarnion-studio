% Build an octonion associator tensor and evaluate it without changing grouping.
algebra O=builtin_algebra("octonion");
record T=symstructure("associator_tensor",O);
assert(T.execution=="completed" && T.evidence=="exact_identity_checked");
assert(T.tensor_rank==4 && T.dimension==8);
assert(T.first_pair=="antisymmetric" && T.last_pair=="antisymmetric");

% In one-based matrix indices the input triple (e1,e3,e4) occupies column 93.
assert(symzero(T.value(7,93)-2)=="proved");

syms u real;
a=symfromcomponents([0;u;0;0;0;0;0;0],O);
b=symfromcomponents(symexactmatrix("[0;0;0;1;0;0;0;0]"),O);
c=symfromcomponents(symexactmatrix("[0;0;0;0;1;0;0;0]"),O);
record contraction=symstructure("associator_tensor",O,options(left=a,middle=b,right=c));
assert(contraction.execution=="completed" && contraction.contracted==1);
assert(symzero(contraction.value(7,1)-2*u)=="proved");

display("Coordinates of (a*b)*c - a*(b*c)");
mathdisplay(contraction.value);
