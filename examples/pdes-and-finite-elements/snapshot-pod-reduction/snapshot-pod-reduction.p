% Each column is an observed state and each row is one real coordinate.
matrix observations=[13,7,10,10;-4,-4,-3,-5;2,2,2,2];
record reduced=pod(observations,1,options(center=1));
matrix centered=observations-reduced.mean*ones(1,4);
matrix projected=transpose(reduced.basis)*centered;
matrix reconstructed=reduced.mean*ones(1,4)+reduced.basis*projected;
real observed_error=norm(observations-reconstructed,"fro");

assert(norm(projected-reduced.coordinates,"fro")<1e-13);
assert(norm(reconstructed-reduced.reconstruction,"fro")<1e-13);
assert(abs(reduced.retained_energy_fraction-0.9)<1e-14);
assert(abs(observed_error-sqrt(2))<1e-13);
assert(abs(observed_error-reduced.discarded_frobenius)<1e-13);
assert(reduced.verification=="numerical_residual_checked");

display("Rank-one snapshot coordinates",reduced.coordinates);
display("Reconstructed states",reduced.reconstruction);
display("Retained energy fraction",reduced.retained_energy_fraction);
display("Observed and predicted Frobenius error",observed_error,reduced.discarded_frobenius);

