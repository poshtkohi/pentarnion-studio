% Find the exact real intersection of two affine planes in x and y.
syms x y z real;
record sum_rule=sympredicate("eq",x+y,1);
record offset_rule=sympredicate("eq",x-y,"-1/3");
record positive=sympredicate("gt",x);
record admissible=sympredicate("and",sum_rule,offset_rule,positive);
record affine=symfeasible(admissible);
assert(affine.status=="feasible");
assert(affine.evidence=="exact_affine_sign_partition");
assert(affine.witness_kind=="rational_tuple");
assert(affine.satisfying_cells==1);
assert(symtruth(admissible,options(x="1/3",y="2/3"))=="true");
display(affine.text);

% A strict cycle is impossible even when the other bounds permit equality.
record increasing=sympredicate("and",sympredicate("gt",x,y),sympredicate("ge",y,z),sympredicate("ge",z,x));
record impossible=symfeasible(increasing);
assert(impossible.status=="contradictory");
display(impossible.text);

% The comparison cancels algebraically, but the diagonal x=y stays excluded.
record ratio=sympredicate("eq",(x-y)/(x-y),1);
record boundary=sympredicate("eq",x,y);
record excluded=symfeasible(sympredicate("and",ratio,boundary));
assert(excluded.status=="contradictory");
assert(excluded.undefined_cells==1);
record defined_at_boundary=symfeasible(sympredicate("and",sympredicate("defined",1/(x-y)),boundary));
assert(defined_at_boundary.status=="contradictory");
assert(defined_at_boundary.undefined_cells==0);

% A coupled nonlinear inequality can now be certified in three variables.
record coupled=symfeasible(sympredicate("gt",x*y-z));
assert(coupled.status=="feasible" && coupled.coverage=="complete_trivariate_real");
