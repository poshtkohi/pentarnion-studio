% Quaternion associativity and an octonion counterexample are exact evidence.
algebra H=builtin_algebra("quaternion");
algebra O=builtin_algebra("octonion");
record associative=sympredicate("algebra_property",H,"associative");
record octonion_associative=sympredicate("algebra_property",O,"associative");
assert(symtruth(associative)=="true");
assert(symtruth(octonion_associative)=="false");

% A numerically checked floating multiplication table leaves this claim unknown.
algebra F=import_algebra("floating-coefficient-table.json");
record undecided=sympredicate("algebra_property",F,"associative");
assert(symtruth(undecided)=="unknown");
assert(symfeasible(undecided).status=="unknown");

% An exact pole is outside the membership domain and selects the fallback.
syms x real;
record regular=sympredicate("defined",1/x);
record response=sympiecewise(regular,1/x,0);
assert(symtruth(regular,options(x=0))=="false");
assert(symtruth(regular,options(x="1/3"))=="true");
record fallback=symselect(response,options(x=0));
assert(fallback.status=="otherwise");
assert(symzero(fallback.value)=="proved");
record singular=symfeasible(sympredicate("and",associative,sympredicate("not",regular)));
assert(singular.status=="feasible");
assert(singular.witness_kind=="isolated_real_root");
display(singular.text);
