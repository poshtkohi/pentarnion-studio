% Two equally probable coin biases followed by a single observed success.
matrix coin_weights=[1;1];
matrix coin_biases=[0.25;0.75];
record coin_posterior=bayes_discrete(coin_weights,[log(0.25);log(0.75)],coin_biases);
assert(abs(coin_posterior.posterior(1,1)-0.25)<1e-13);
assert(abs(coin_posterior.posterior(2,1)-0.75)<1e-13);
assert(abs(exp(coin_posterior.log_evidence)-0.5)<1e-13);
assert(coin_posterior.map_index==2);
assert(abs(coin_posterior.mean(1,1)-0.625)<1e-13);
assert(abs(coin_posterior.covariance(1,1)-0.046875)<1e-13);
display(coin_posterior.posterior);

% Explicitly rule out the first candidate without renormalizing the prior.
record coin_masked=bayes_discrete(coin_weights,[log(0.25);log(0.75)],options(impossible=[1;0]));
assert(coin_masked.posterior(2,1)==1);
assert(abs(exp(coin_masked.log_evidence)-0.375)<1e-13);
