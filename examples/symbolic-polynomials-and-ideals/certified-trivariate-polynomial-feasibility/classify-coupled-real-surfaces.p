% Classify a fully coupled real region with no bounding box.
syms x y z real;
record impossible=symfeasible(sympredicate("lt",x^2+y^2+z^2,-1));
assert(impossible.status=="contradictory");
assert(impossible.coverage=="complete_trivariate_real");

% Only one branch contains a positive fourth-root point.
record positive=sympredicate("and",sympredicate("eq",x^2,2),
    sympredicate("eq",y,1),sympredicate("eq",z^2,x*y),
    sympredicate("gt",x),sympredicate("gt",z));
record conjugate=sympredicate("and",sympredicate("eq",x^2,2),
    sympredicate("eq",y,1),sympredicate("eq",z^2,-x*y),sympredicate("gt",x));
record isolated=symfeasible(sympredicate("or",positive,conjugate));
assert(isolated.status=="feasible" && isolated.satisfying_cells==1);
assert(isolated.witness_kind=="trivariate_algebraic_tuple");
display(isolated.text);

% The same certificate excludes an impossible three-parameter rank drop.
record rank_cases=sympoly("rational_system_cases",x^2+y^2+z^2+1,
    [x;y;z],options(rows=1,columns=1));
assert(rank_cases.case_count==1 && rank_cases.unresolved_feasibility_count==0);
