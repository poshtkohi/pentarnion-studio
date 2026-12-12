% Ordered products are the columns e1*e1, e1*e2, e2*e1 and e2*e2.
syms t real;
symbolic_matrix T=[1,0,0,0;0,1,t,0];
record associative=sympredicate("algebra_property_family",T,t,"associative");
record all_associative=symfeasible(associative);
assert(all_associative.status=="feasible");
assert(all_associative.satisfying_cells==2);
assert(symtruth(associative,options(t=0))=="true");
assert(symtruth(associative,options(t=1))=="true");
assert(symtruth(associative,options(t="1/2"))=="false");
display(associative.text);

% Commutativity adds a stricter condition and can be composed with real assumptions.
record commutative=sympredicate("algebra_property_family",T,t,"commutative");
record positive=sympredicate("gt",t);
record two_properties=symfeasible(sympredicate("and",associative,commutative,positive));
assert(two_properties.satisfying_cells==1);
display(two_properties.text);

% At the pole the original table has no value, even when the identity simplifies.
symbolic_matrix R=[1,0,0,0;0,1,t/(t-2),0];
record rational_associativity=sympredicate("algebra_property_family",R,t,"associative");
record family_report=symfeasible(rational_associativity);
assert(family_report.satisfying_cells==1);
assert(family_report.undefined_cells==1);
assert(symtruth(rational_associativity,options(t=2))=="unknown");
display(family_report.text);
