% For Y=X1^2 and correlation .5, X2 has a nonzero Shapley effect through dependence.
matrix input_cov=[1,.5;.5,1];
matrix response_square=[1,0;0,0];
record centered_effects=shapley_gaussian_quadratic([0;0],input_cov,[0;0],response_square);
assert(abs(centered_effects.response_variance-2)<1e-12);
assert(abs(centered_effects.effects(2)-1.0/32)<1e-12);
record shifted_effects=shapley_gaussian_quadratic([1;-.25],input_cov,[0;0],response_square);
assert(abs(shifted_effects.response_variance-6)<1e-12);
assert(abs(shifted_effects.variance_contributions(2)-9.0/16)<1e-12);

% For Y=(X1+X2)^2 and unequal correlated inputs, the effects differ.
record interaction_effects=shapley_gaussian_quadratic([0;0],[4,1;1,1],[0;0],[1,1;1,1]);
assert(abs(interaction_effects.response_variance-98)<1e-12);
assert(abs(interaction_effects.effects(1)-1153.0/1568)<1e-12);
assert(abs(interaction_effects.effects(2)-415.0/1568)<1e-12);
display("Effects for the centered and shifted square",centered_effects.effects,shifted_effects.effects);
display("Effects for unequal correlated inputs with a quadratic interaction",interaction_effects.effects);
