% Compare an uninformative design and one that determines the hypothesis.
matrix prior=[1;1];
matrix likelihoods=[0.5,0.5,1,0;0.5,0.5,0,1];
record comparison=bayes_design(prior,likelihoods,2);
assert(comparison.best_index==2);
assert(abs(comparison.information_gain(1))<1e-14);
assert(abs(comparison.information_gain(2)-log(2))<1e-14);
assert(abs(comparison.expected_entropy(1)-log(2))<1e-14);
assert(abs(comparison.expected_entropy(2))<1e-14);
assert(abs(comparison.predictive(2,1)-0.5)<1e-14);
display("Expected information gain in nats: ",comparison.information_gain);
