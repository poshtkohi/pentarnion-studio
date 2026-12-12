% Compare branch-safe inverse functions and a complex special function.
use_algebra("A_gamma",gamma=1);
symbolic_matrix inside=symexactmatrix("[1/2,1/2;0,0]");
record inverse=symadvanced("complex_enclosure",inside,options(function="asin",bits=192));
assert(inverse.evidence=="interval_certified");
assert(inverse.branch=="principal");

record recovered=symadvanced("complex_enclosure",inverse.value,options(function="sin",bits=192));
assert(recovered.outcome=="enclosed");
assert(symtruth(sympredicate("le",recovered.value(1,1)-symexact("1/2")))=="true");
assert(symtruth(sympredicate("ge",recovered.value(1,2)-symexact("1/2")))=="true");

symbolic_matrix pi_cut=symexactmatrix("[2,3;-1/8,1/8]");
record cut=symadvanced("complex_enclosure",pi_cut,options(function="asin"));
assert(cut.outcome=="inconclusive" && cut.has_value==0);

symbolic_matrix positive=symexactmatrix("[5,5;0,0]");
record factorial=symadvanced("complex_enclosure",positive,options(function="gamma",bits=192));
assert(factorial.outcome=="enclosed");
assert(symtruth(sympredicate("le",factorial.value(1,1)-24))=="true");
assert(symtruth(sympredicate("ge",factorial.value(1,2)-24))=="true");
display(inverse.text);
display(cut.diagnostic);
display(factorial.text);
