% A quartic posterior for x and a conditional Gaussian for y.
% The Gaussian proposal has a different shape and mean than the target.
native function real correlated_target(real x,real y) {
    real square=x*x;
    real residual=y-.7*x;
    return -.5*square-.125*square*square-residual*residual/.4;
}
matrix starts=[-1,-1;0,0;1,1];
matrix proposal_cov=[1,.5;.5,.5];
record fitted=bayes_metropolis(@correlated_target,starts,
    options(proposal_covariance=proposal_cov,proposal_center=[.2;-.1],seed=17,warmup=60,draws=2400));
assert(fitted.method=="independence_metropolis_hastings_split_rank");
assert(fitted.proposal_multiplier(1)==1 && fitted.proposal_factor(2,1)==.5);
assert(fitted.proposal_factor(2,2)==.5);
real expected_variance=.579204772638484;
assert(abs(fitted.mean(1))<.09 && abs(fitted.mean(2))<.09);
assert(abs(fitted.covariance(1,1)-expected_variance)<.09);
assert(abs(fitted.covariance(1,2)-.7*expected_variance)<.09);
assert(abs(fitted.covariance(2,2)-(.49*expected_variance+.2))<.09);
display("Posterior covariance and proposal factor: ",fitted.covariance," ",fitted.proposal_factor);
