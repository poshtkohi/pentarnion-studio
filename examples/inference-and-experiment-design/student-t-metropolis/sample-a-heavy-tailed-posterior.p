native function real long_tailed_target(real x) {
    return -3*log(1+x*x/5);
}

% Use a fixed Student t proposal that agrees with the target density.
record fit=bayes_metropolis(@long_tailed_target,[-2;-.5;.5;2],options(
    proposal_df=5,proposal_center=[0],proposal_scatter=[1],seed=327,warmup=20,draws=2500));
assert(fit.method=="student_t_independence_metropolis_hastings_split_rank");
assert(fit.proposal_df==5 && fit.acceptance(1)>0.999 && fit.acceptance(2)>0.999 && fit.acceptance(3)>0.999 && fit.acceptance(4)>0.999);
assert(abs(fit.mean(1))<0.07 && abs(fit.covariance(1,1)-5/3)<0.15);

% Omit the center for a symmetric Student t random walk.
record walk=bayes_metropolis(@long_tailed_target,[-2;-.5;.5;2],options(
    proposal_df=5,scales=[1],seed=327,warmup=400,draws=2500));
assert(walk.method=="student_t_random_walk_metropolis_split_rank");
assert(abs(walk.mean(1))<0.13 && abs(walk.covariance(1,1)-5/3)<0.35);
display("Independence variance and random-walk variance",fit.covariance,walk.covariance);
