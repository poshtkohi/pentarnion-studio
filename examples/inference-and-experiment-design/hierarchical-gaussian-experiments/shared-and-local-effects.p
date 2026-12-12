% Compare effects across two independent experiments using one shared intercept.
% Both local intercepts have prior variance 1 and every measurement has variance 1.
record trial_a=options(shared_design=1,local_design=1,observations=2,noise=1);
record trial_b=options(shared_design=1,local_design=1,observations=4,noise=1);
record repeated=bayes_gaussian_hierarchical(0,1,1,(trial_a,trial_b));
assert(repeated.experiment_count==2);
assert(abs(repeated.shared_mean(1)-1.5)<1e-12);
assert(abs(repeated.local_means(1,1)-.25)<1e-12 && abs(repeated.local_means(2,1)-1.25)<1e-12);
assert(abs(repeated.joint_covariance(2,3)-.125)<1e-12);
assert(abs(repeated.predictive_mean(1)-1.75)<1e-12 && abs(repeated.predictive_mean(2)-2.75)<1e-12);
assert(repeated.prediction_scope=="repeat_observed_experiments");

% A held-out trial has a new local effect, unconditioned by the first two trials.
record held_out=bayes_gaussian_hierarchical(0,1,1,(trial_a,trial_b),options(
    prediction=options(shared_design=1,local_design=1,noise=1)));
assert(held_out.prediction_scope=="new_experiment");
assert(abs(held_out.predictive_mean(1)-1.5)<1e-12);
assert(abs(held_out.predictive_covariance(1,1)-2.5)<1e-12);
display("Shared posterior mean",repeated.shared_mean);
display("Experiment-local posterior means",repeated.local_means);
display("Predictive variance for an independent held-out experiment",held_out.predictive_covariance);
