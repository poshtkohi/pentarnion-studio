% The two finite poles are conjugate roots of x^2+1.
% Their residues in the pole field are -a/2, giving the rational rate 1/(x^2+1).
syms x real;
symbolic_matrix L=[2*x-1;0;(x^2+1)^2];
record factorization=sympoly("operator_factor",L,x,options(search="fuchsian_algebraic_rank_one"));
assert(factorization.outcome=="exact_factor" && factorization.rank_one_search_complete==1);
assert(symzero(factorization.remainder(1))=="proved");
display(factorization.fuchsian_data);
mathdisplay(factorization.right_factor);

% The local exponents of this operator need sqrt(2), which is absent from Q(i).
symbolic_matrix incompatible=[1;0;(x^2+1)^2];
record excluded=sympoly("operator_factor",incompatible,x,options(search="fuchsian_algebraic_rank_one"));
assert(excluded.outcome=="no_rational_rank_one_factor" && excluded.rank_one_search_complete==1);
