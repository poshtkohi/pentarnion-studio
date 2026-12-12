% Enclose a complex square root on an exact negative real point.
use_algebra("A_gamma",gamma=1);
symbolic_matrix negative=symexactmatrix("[-2,-2;0,0]");
record upper_root=symadvanced("complex_enclosure",negative,options(function="sqrt",bits=160));
assert(upper_root.has_value==1);
assert(upper_root.evidence=="interval_certified");
assert(upper_root.outcome=="enclosed");
display(upper_root.text);

% Reuse the exact endpoints in another certified operation.
record squared=symadvanced("complex_enclosure",upper_root.value,options(function="mul",rhs=upper_root.value,bits=160));
assert(squared.has_value==1);
symbolic lower=squared.value(1,1);
symbolic upper=squared.value(1,2);
assert(symtruth(sympredicate("le",lower+2))=="true");
assert(symtruth(sympredicate("ge",upper+2))=="true");

% A box crossing the cut cannot be certified on a single smooth branch.
symbolic_matrix crossing=symexactmatrix("[-2,-1;-1/100,1/100]");
record unresolved=symadvanced("complex_enclosure",crossing,options(function="sqrt"));
assert(unresolved.has_value==0);
assert(unresolved.outcome=="inconclusive");
display(unresolved.diagnostic);
