% Recover a constant Poisson tensor and a nonconstant three-coordinate tensor.
syms x y z real;
symbolic energy=(x^2+y^2)/2;
record canonical_tensor=sympoly("poisson_synthesize",[y;-x],[x;y],options(hamiltonian=energy));
assert(canonical_tensor.synthesis_status=="verified" && canonical_tensor.unique_in_family==1);
assert(symzero(canonical_tensor.value(1,2)-1)=="proved");

symbolic conserved=z+energy;
symbolic_matrix vector_field=[(1+z)*y;-(1+z)*x;0];
record reconstructed=sympoly("poisson_synthesize",vector_field,[x;y;z],
    options(hamiltonian=energy,casimir=conserved));
assert(reconstructed.synthesis_status=="verified" && reconstructed.unique_in_family==1);
assert(reconstructed.poisson_status=="verified" && reconstructed.casimir_status=="verified");
assert(symzero(reconstructed.multiplier-1-z)=="proved");
mathdisplay(reconstructed.value);

% A field that changes the requested Hamiltonian has no constant skew witness.
record excluded=sympoly("poisson_synthesize",[x;0],[x;y],options(hamiltonian=x));
assert(excluded.synthesis_status=="no_match_in_declared_family" && excluded.has_value==0);
display(excluded.synthesis_status);