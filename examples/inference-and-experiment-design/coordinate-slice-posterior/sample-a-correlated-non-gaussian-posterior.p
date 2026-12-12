% A compiled non-Gaussian density with a correlated second coordinate.
native function real log_target(real x,real y) {
    real delta=y-.7*x;
    return -.5*x*x-.125*x*x*x*x-delta*delta/.4;
}
native function real predict_square(real x,real y,real noise) {
    return x*x+.2*noise;
}
record posterior=bayes_slice(@log_target,[-1,-1;0,0;1,1],options(
    seed=8217,warmup=200,draws=1500,scales=[1,.7],
    predictive=@predict_square,predictive_normals=1));
assert(posterior.method=="coordinate_slice_stepping_out_split_rank");
assert(posterior.max_steps_out==32 && posterior.max_shrinks==1024);
assert(posterior.initial_states(1,1)==-1 && posterior.initial_widths(2,2)==.7);
assert(abs(posterior.mean(1))<.1 && abs(posterior.mean(2))<.1);
assert(abs(posterior.covariance(1,2)-.7*posterior.covariance(1,1))<.09);
assert(posterior.rhat(1)<1.08 && posterior.rhat(2)<1.08);
assert(posterior.bulk_ess(1)>80 && posterior.diagnostics_available(1)==1);
display("Posterior mean and covariance",posterior.mean,posterior.covariance);
display("Split diagnostics",posterior.rhat,posterior.bulk_ess);
display("Predictive mean",posterior.predictive_mean);
