% The generic HMC path differentiates a compiled, nonconjugate log target.
native function real log_target(real x,real y) {
    real delta=y-.7*x;
    return -.5*x*x-.125*x*x*x*x-delta*delta/.4;
}
record general=bayes_hmc(@log_target,[-1,-1;0,0;1,1],
    options(step_size=.13,leapfrog_steps=12,mass=[1;.7],seed=5371,warmup=350,draws=1200));
assert(general.gradient_evaluations>3600 && general.rhat(1)<1.12);
assert(abs(general.mean(1))<.13);
display(general.covariance);

% Fit a common location, group shrinkage and observation-dependent noise.
matrix y=[-1.2;-.8;-.7;.6;1;1.3];
matrix groups=[1;1;1;2;2;2];
matrix H=[1,-1;1,0;1,1;1,-1;1,0;1,1];
matrix R=[1,.2,0,0,0,0;.2,1,0,0,0,0;0,0,1,0,0,0;
          0,0,0,1,.2,0;0,0,0,.2,1,0;0,0,0,0,0,1];
% Columns are location, log group scale, two log noise coefficients, and two latents.
matrix starts=[-.2,-.4,-.7,0,-.8,.8;0,0,-.5,.05,-1,1;.2,-.2,-.6,-.05,-.75,.75];
record hierarchy=bayes_hierarchical_hmc(y,groups,starts,
    options(noise_design=H,noise_correlation=R,prior_mean=[0;0;-1;0],
            prior_scales=[3;.75;.8;.65],step_size=.04,leapfrog_steps=16,
            seed=1721,warmup=350,draws=800));
assert(hierarchy.group_count==2 && hierarchy.noise_coefficients==2);
assert(hierarchy.gradient_evaluations>2400 && abs(hierarchy.mean(1))<1.4);
display(hierarchy.mean);
display(hierarchy.hmc_divergences);
