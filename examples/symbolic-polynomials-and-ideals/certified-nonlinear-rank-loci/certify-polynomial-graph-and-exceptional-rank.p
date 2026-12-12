% The feasibility search has no user-supplied bounds.
syms x y real;
record unbounded=symfeasible(sympredicate("and",
    sympredicate("eq",y,x^2),sympredicate("gt",y,2),sympredicate("lt",x)));
assert(unbounded.status=="feasible" && unbounded.coverage=="complete_polynomial_graph_real");
display(unbounded.witness);

% Only the positive point survives the final inequality.
record isolated=symfeasible(sympredicate("and",
    sympredicate("eq",x^2,2),sympredicate("eq",y,x^3),sympredicate("gt",y)));
assert(isolated.status=="feasible" && isolated.satisfying_cells==1);
assert(isolated.witness_kind=="isolated_algebraic_tuple");
display(isolated.witness);

% Rank zero is attained only at two irrational parameter tuples.
record real_locus=sympoly("rational_system_cases",[x^2-2,y-x^3,y-2*x],
    [x;y],options(rows=1,columns=2,augmented=1));
record nonreal_locus=sympoly("rational_system_cases",[x^2+1,y-x^3,y-2*x],
    [x;y],options(rows=1,columns=2,augmented=1));
assert(real_locus.generic_rank==1 && nonreal_locus.generic_rank==1);
assert(real_locus.case_count==3 && nonreal_locus.case_count==1);
mathdisplay(real_locus);
