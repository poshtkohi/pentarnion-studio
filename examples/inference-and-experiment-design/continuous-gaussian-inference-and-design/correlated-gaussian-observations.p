% Correlated data errors change a continuous Gaussian posterior.
matrix eye2=[1,0;0,1];
matrix R=[2,1;1,2];
matrix obs=[1;-1];
record result=bayes_linear_gaussian([0;0],eye2,eye2,obs,R,
    options(prediction=[1,1],prediction_noise=.25));
assert(abs(result.mean(1)-.5)<1e-12 && abs(result.mean(2)+.5)<1e-12);
assert(abs(result.covariance(1,1)-.625)<1e-12 && abs(result.covariance(1,2)-.125)<1e-12);
assert(abs(result.predictive_mean(1))<1e-12 && abs(result.predictive_covariance(1,1)-1.75)<1e-12);
assert(abs(result.information_gain-.5*log(8/3))<1e-12);
assert(abs(result.whitened_data_residual-1)<1e-12);

record designs=bayes_gaussian_design(eye2,(options(H=[1,0],noise=1),options(H=[2,0],noise=1)));
assert(designs.best_index==2);
assert(abs(designs.information_gain(1)-.5*log(2))<1e-12);
assert(abs(designs.information_gain(2)-.5*log(5))<1e-12);
display("Gaussian posterior mean: ",result.mean,"  Best design: ",designs.best_index);
