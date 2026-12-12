% The rational matrix has two rank-one branches and three excluded lines.
syms x y real;
M = [x/(x+y),0,(y-3)/(y-3);0,y/(x-y),0];
record loci=sympoly("rational_system_cases",M,[x;y],options(rows=2,columns=2,augmented=1));
assert(loci.generic_rank==2 && loci.case_count==3 && loci.unresolved_feasibility_count==0);
assert(loci.verification=="exact_determinantal_certificates");
mathdisplay(loci);

% At (2,1), the original augmented system has unique solution (3/2,0).
record regular=sympoly("rational_system_cases",M,[x;y],options(rows=2,columns=2,augmented=1,rhs=symexact([2;1])));
assert(regular.specialized_rank==2 && regular.domain_status=="in_domain");
assert(symzero(regular.value(1,1)-symexact("3/2"))=="proved");
assert(symzero(regular.value(2,1))=="proved");
mathdisplay(regular);

% The rank drops to one when y=0 and x is nonzero.
record rank_one=sympoly("rational_system_cases",M,[x;y],options(rows=2,columns=2,augmented=1,rhs=symexact([2;0])));
assert(rank_one.specialized_rank==1 && rank_one.domain_status=="in_domain");
mathdisplay(rank_one);

% Cancelling (y-3)/(y-3) still leaves y=3 outside the input domain.
record missing=sympoly("rational_system_cases",M,[x;y],options(rows=2,columns=2,augmented=1,rhs=symexact([1;3])));
assert(missing.domain_status=="excluded" && missing.case_count==0);
mathdisplay(missing);
