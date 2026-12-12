% Inspect an unbounded rational-polynomial region and its exact witness.
syms x y real;
record region=symfeasible(sympredicate("and",
    sympredicate("gt",x*y,1000),sympredicate("gt",x),sympredicate("gt",y)));
assert(region.status=="feasible" && region.coverage=="complete_bivariate_real");
assert(region.witness_kind=="rational_tuple");
display(region.text);

% Exclusion here covers every real x and y.
record empty_region=symfeasible(sympredicate("and",
    sympredicate("gt",x*y,1),sympredicate("gt",x),sympredicate("lt",y)));
assert(empty_region.status=="contradictory" && empty_region.coverage=="complete_bivariate_real");

% A genuinely algebraic fibre uses the chosen conjugate of each coordinate.
record positive=sympredicate("and",sympredicate("eq",x^2,2),
    sympredicate("eq",y^2,x),sympredicate("gt",x),sympredicate("gt",y));
record nonphysical=sympredicate("and",sympredicate("eq",x^2,2),
    sympredicate("eq",y^2,-x),sympredicate("gt",x),sympredicate("gt",y));
record isolated=symfeasible(sympredicate("or",positive,nonphysical));
assert(isolated.status=="feasible" && isolated.satisfying_cells==1);
assert(isolated.witness_kind=="bivariate_algebraic_tuple");
display(isolated.text);

% Over the entire plane, x^2+y^2+1 cannot create a rank-zero branch.
record full_row=sympoly("rational_system_cases",x^2+y^2+1,[x;y],
    options(rows=1,columns=1));
assert(full_row.case_count==1 && full_row.unresolved_feasibility_count==0);

% Three independent nonlinear blocks retain an exact product witness.
syms z real;
record independent=symfeasible(sympredicate("and",sympredicate("gt",x^2,2),
    sympredicate("eq",y^2,3),sympredicate("gt",y),sympredicate("lt",z^2,1)));
assert(independent.status=="feasible" && independent.coverage=="complete_separable_real");
assert(independent.witness_kind=="separable_tuple");
display(independent.text);
