% The invariant branch a=0 yields a stationary observation even when x starts nonzero.
syms x a y y1 real;
record restricted=sympoly("differential_eliminate",[a*x;x^2],x,
    options(parameters=a,jets=[y,y1],branch=a));
assert(restricted.outcome=="certified_relations");
assert(restricted.branch_status=="verified_invariant_branch" && restricted.branch_constraint_count==1);
record check_derivative=sympoly("reduce",y1,[a;y;y1],options(rhs=restricted.value));
assert(symzero(check_derivative.value)=="proved");
mathdisplay(restricted.value);
display(restricted.branch_conditions);

% Branch x=0 is excluded because the original model has a pole there.
record excluded=sympoly("differential_eliminate",[1/x;x],x,options(jets=[y,y1],branch=x));
assert(excluded.outcome=="no_admissible_branch");
assert(excluded.branch_status=="incompatible_domain" && excluded.relation_count==0);
display(excluded.domain_conditions);

% The nearby exact nonzero branch remains admissible, with its exact reciprocal.
symbolic epsilon=symexact("1/1000000000000000000000000000000");
record near_pole=sympoly("differential_eliminate",[symexact(0);1/x],x,
    options(jets=[y,y1],branch=x-epsilon));
assert(near_pole.branch_status=="verified_invariant_branch");
record check_reciprocal=sympoly("reduce",y-symexact("1000000000000000000000000000000"),
    [y;y1],options(rhs=near_pole.value));
assert(symzero(check_reciprocal.value)=="proved");
