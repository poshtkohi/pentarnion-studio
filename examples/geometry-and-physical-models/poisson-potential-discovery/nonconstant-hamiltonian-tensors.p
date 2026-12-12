syms x y z real;
symbolic H=(x^2+y^2)/2;

% The solver discovers C=x*z+z^2/2 up to a homogeneous potential.
symbolic_matrix spatial=[(x+z)*y;-(x+z)*x;-y*z];
record found=sympoly("poisson_synthesize",spatial,[x;y;z],options(hamiltonian=H,casimir_degree=2));
assert(found.synthesis_status=="verified" && found.casimir_status=="verified");
assert(found.poisson_status=="verified" && found.potential_family_dimension==1);
mathdisplay(found.casimir_potential);
mathdisplay(found.potential_directions);

% The same model with a lower ansatz degree is impossible within that degree.
record linear=sympoly("poisson_synthesize",spatial,[x;y;z],options(hamiltonian=H,casimir_degree=1));
assert(linear.synthesis_status=="no_match_in_declared_family");

symbolic_matrix planar=[(1+x^2)*y;-(1+x^2)*x];
record plane=sympoly("poisson_synthesize",planar,[x;y],options(hamiltonian=H,planar_polynomial=1));
assert(plane.synthesis_status=="verified" && plane.unique_in_family==1);
assert(symzero(plane.multiplier-1-x^2)=="proved");
mathdisplay(plane.value);
