% Find a Hamiltonian and rank-two Poisson tensor for a nonlinear 4D field.
syms x y z w s real;
symbolic_matrix field=[x*y;0;0;0];
record generated=sympoly("poisson_synthesize",field,[x;y;z;w],
    options(rank_two=1,hamiltonian_degree=1,frame_degree=1));
assert(generated.synthesis_status=="verified" && generated.hamiltonian_status=="matched");
mathdisplay(generated.hamiltonian);

% The supplied frame does not commute, but its span with the field is involutive.
record supplied=sympoly("poisson_synthesize",field,[x;y;z;w],
    options(rank_two=1,hamiltonian=y,frame=[0;y;0;0]));
assert(supplied.synthesis_status=="verified" && supplied.poisson_status=="verified");
assert(symzero(supplied.value(1,2)-x*y)=="proved");

% The Darboux factors x and y have the same cofactor, giving the integral y/x.
record quotient_integrals=sympoly("discover_rational_integrals",[x^2;x*y],[x;y]);
assert(quotient_integrals.outcome=="verified_integrals" && quotient_integrals.factor_count==2);
assert(symzero(quotient_integrals.value(1)-y/x)=="proved");
mathdisplay(quotient_integrals.value);

% The parabola is invariant and its induced scalar field is s'=1.
record parabola=sympoly("restrict_polynomial_flow",[1;2*x],[x;y],
    options(chart=s,embedding=[s;s^2],projection=x));
assert(parabola.outcome=="verified" && parabola.inverse_verified==1);
assert(symzero(parabola.value(1)-1)=="proved");
record bad=sympoly("restrict_polynomial_flow",[1;3*x],[x;y],
    options(chart=s,embedding=[s;s^2],projection=x));
assert(bad.outcome=="not_invariant");
mathdisplay(parabola.value);

% Search rational point generators with a common polynomial denominator.
syms t real;
symbolic_matrix moving_field=[y;0];
record rational_symmetry=sympoly("search_time_symmetries",moving_field,[x;y],
    options(time=t,degree=0,denominator=y));
assert(rational_symmetry.verification=="algebraic_certificate_verified" && rational_symmetry.basis_dimension==2);
assert(symzero(rational_symmetry.denominator-y)=="proved");
