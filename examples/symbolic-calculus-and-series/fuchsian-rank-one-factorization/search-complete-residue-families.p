% Legendre order six: the search derives the polynomial degree from infinity.
syms x real;
symbolic_matrix L=[42;-2*x;1-x^2];
record legendre_factor=sympoly("operator_factor",L,x,options(search="fuchsian_rank_one"));
assert(legendre_factor.outcome=="exact_factor" && legendre_factor.rank_one_search_complete==1);
symbolic monic_legendre=x^6-15*x^4/11+5*x^2/11-5/231;
assert(symzero(legendre_factor.polynomial_witness-monic_legendre)=="proved");
assert(symzero(legendre_factor.remainder(1))=="proved");
mathdisplay(legendre_factor.right_factor);

% Euler's equation has no rational exponents and no rational rank-one factor.
symbolic_matrix Euler=[-2;x;x^2];
record absent=sympoly("operator_factor",Euler,x,options(search="fuchsian_rank_one"));
assert(absent.outcome=="no_rational_rank_one_factor" && absent.rank_one_search_complete==1);

% A common irregular exponential is removed automatically by the trace gauge.
symbolic_matrix twisted=[x^2-1-2/x^2;-2*x;1];
record gauge=sympoly("operator_factor",twisted,x,options(search="fuchsian_rank_one"));
assert(gauge.outcome=="exact_factor" && gauge.gauge_mode=="automatic_trace_gauge");
assert(symzero(gauge.fuchsian_gauge-x)=="proved");
mathdisplay(gauge.right_factor);

% The work limit can defer the decision without falsely proving absence.
record capped=sympoly("operator_factor",L,x,options(search="fuchsian_rank_one",max_degree=2));
assert(capped.outcome=="rank_one_search_unresolved" && capped.rank_one_search_complete==0);
