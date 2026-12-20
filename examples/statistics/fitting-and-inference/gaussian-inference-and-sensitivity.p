% Correlated observation errors in a two-variable Gaussian linear model.
matrix prior_covariance=[1,0;0,1];
matrix observations=[1;-1];
matrix noise_covariance=[2,1;1,2];
record posterior=bayes_linear_gaussian([0;0],prior_covariance,prior_covariance,
    observations,noise_covariance,options(prediction=[1,1],prediction_noise=0.25));
assert(abs(posterior.mean(1)-0.5)<1e-12 && abs(posterior.mean(2)+0.5)<1e-12);
assert(abs(posterior.covariance(1,1)-0.625)<1e-12);
assert(abs(posterior.covariance(1,2)-0.125)<1e-12);
assert(abs(posterior.predictive_mean(1))<1e-12);
assert(abs(posterior.predictive_covariance(1,1)-1.75)<1e-12);
display("Gaussian posterior mean:",posterior.mean);
display("Gaussian posterior covariance:",posterior.covariance);

% Compare two possible observations by expected Gaussian information gain.
record design=bayes_gaussian_design(prior_covariance,
    (options(H=[1,0],noise=1),options(H=[2,0],noise=1)));
assert(design.best_index==2);
assert(abs(design.information_gain(1)-0.5*log(2))<1e-12);
assert(abs(design.information_gain(2)-0.5*log(5))<1e-12);
display("Information gain for competing designs:",design.information_gain);

% Allocate variance of X1+2*X2 when inputs have correlation 0.5.
record effects=shapley_gaussian([1;2],[1,0.5;0.5,1]);
assert(effects.subsets==4);
assert(abs(effects.response_variance-7)<1e-12);
assert(abs(effects.effects(1)-19/56)<1e-12);
assert(abs(effects.effects(2)-37/56)<1e-12);
display("Correlated Gaussian response variance:",effects.response_variance);
display("Normalised Shapley effects:",effects.effects);