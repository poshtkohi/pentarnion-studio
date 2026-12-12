% Share response variance between correlated Gaussian inputs.
use_algebra("A_gamma", gamma=1);
record effect=shapley_gaussian([1;2],[1,0.5;0.5,1]);
assert(effect.subsets==4);
assert(abs(effect.response_variance-7)<1e-12);
assert(abs(effect.effects(1)-19/56)<1e-12);
assert(abs(effect.effects(2)-37/56)<1e-12);
assert(abs(effect.variance_contributions(1)-19/8)<1e-12);
assert(abs(effect.variance_contributions(2)-37/8)<1e-12);
display("Normalized Shapley effects:", effect.effects);
display("Absolute variance contributions:", effect.variance_contributions);

% X_2 is absent from the formula but correlated with X_1. It explains
% shared variation because it helps predict the response.
record shared=shapley_gaussian([1;0],[1,0.8;0.8,1]);
assert(abs(shared.effects(2)-0.32)<1e-12);
display("Effects when only X_1 appears in the response:", shared.effects);
