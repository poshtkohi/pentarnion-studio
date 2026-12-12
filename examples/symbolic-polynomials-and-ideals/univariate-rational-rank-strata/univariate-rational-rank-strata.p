% A real parameter controls the rank and the allowed domain independently.
syms x real;
M = [(x^2-2)/(x-1),0,(x-3)/(x-3);0,(x^2-2)/(x+1),0];
record cases=sympoly("rational_system_cases",M,x,options(rows=2,columns=2,augmented=1));
assert(cases.generic_rank==2 && cases.case_count==2);
assert(cases.verification=="exact_determinantal_certificates");
mathdisplay(cases);
display("Exact denominator multipliers for the two rows");
mathdisplay(cases.row_multipliers);

% At x=2 the original system has the unique solution (1/2, 0).
record regular=sympoly("rational_system_cases",M,x,options(rows=2,columns=2,augmented=1,rhs=symexact("2")));
assert(regular.specialized_rank==2 && regular.domain_status=="in_domain");
assert(symzero(regular.value(1,1)-symexact("1/2"))=="proved");
assert(symzero(regular.value(2,1))=="proved");
mathdisplay(regular);

% At x=3 a cancelled denominator still excludes the original expression.
record excluded=sympoly("rational_system_cases",M,x,options(rows=2,columns=2,augmented=1,rhs=symexact("3")));
assert(excluded.domain_status=="excluded" && excluded.case_count==0);
mathdisplay(excluded);

