% An equilibrium x^2=2 with a positive state has one admissible root.
syms x y z real;
record equilibrium_condition=sympredicate("eq",x^2,2);
record positive=sympredicate("gt",x);
record physical=symfeasible(sympredicate("and",equilibrium_condition,positive));
assert(physical.status=="feasible");
assert(physical.witness_kind=="isolated_real_root");
assert(physical.satisfying_cells==1);
display(physical.text);

% Restricting the same exact equilibrium to (0,1) is contradictory.
record smaller=sympredicate("lt",x,1);
record restricted=symfeasible(sympredicate("and",equilibrium_condition,positive,smaller));
assert(restricted.status=="contradictory");
display(restricted.text);

% Division can exclude a candidate even after its denominator cancels.
record cancellation=sympredicate("eq",x/x,1);
record at_zero=symfeasible(sympredicate("and",cancellation,sympredicate("eq",x)));
assert(at_zero.status=="contradictory");
assert(at_zero.undefined_cells==1);

% Exact specialization removes a free parameter.
record parameterized=sympredicate("lt",x^3+y^3+z^3);
assert(symfeasible(parameterized).status=="unknown");
record specialized=symfeasible(parameterized,options(y="-1/3",z="0"));
assert(specialized.status=="feasible");
assert(specialized.witness_kind=="rational");
