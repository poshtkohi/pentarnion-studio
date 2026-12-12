% Gaussian prior with a Gaussian observation of the squared parameter.
% The resulting posterior density is proportional to exp(-x^2/2-x^4/8).
native function real log_target(real x) {
    real square=x*x;
    return -.5*square-.125*square*square;
}
native function real future_observation(real x, real innovation) {
    return x*x+.5*innovation;
}
matrix starts=[-2;-.5;.5;2];
record posterior=bayes_metropolis(@log_target,starts,options(seed=914,warmup=450,draws=2500,
    lower=-5,upper=5,scales=.9,predictive=@future_observation,predictive_normals=1));
assert(posterior.chains==4 && posterior.draws_per_chain==2500);
assert(size(posterior.samples,1)==10000 && posterior.prediction_dimension==1);
assert(posterior.diagnostics_available(1)==1 && posterior.rhat(1)<1.08);
assert(posterior.bulk_ess(1)>150 && posterior.tail_ess(1)>150);
assert(abs(posterior.mean(1))<.09);
assert(abs(posterior.covariance(1,1)-.579204772638484)<.075);
assert(abs(posterior.predictive_mean(1)-.579204772638484)<.085);
assert(posterior.chain(1)==1 && posterior.chain(2501)==2 && posterior.chain(end)==4);
assert(posterior.support_rejections>0);
display("Posterior variance and predictive mean: ",posterior.covariance(1,1)," ",posterior.predictive_mean(1));
display("Rank split Rhat and bulk ESS: ",posterior.rhat(1)," ",posterior.bulk_ess(1));

% A compiled support flag can represent a target with exact zero density.
native function [real weight,real support] bounded_target(real x) {
    if(x<.25 || x>.75) {return 0.0,0.0;}
    return 0.0,1.0;
}
record bounded=bayes_metropolis(@bounded_target,[.3;.7],options(seed=17,warmup=120,draws=350,scales=.35));
assert(bounded.support_rejections>0 && abs(bounded.mean(1)-.5)<.075);
