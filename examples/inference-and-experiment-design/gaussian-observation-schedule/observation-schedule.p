% Choose two readings from three linear observations with correlated noise.
matrix prior=[1,0;0,1];
matrix measurements=[1,0;1,0;0,1];
matrix observation_noise=[1,.5,0;.5,1,.5;0,.5,1];
record design=bayes_gaussian_schedule(prior,measurements,observation_noise,2);

% Whitened information determinants are 7/3, 4 and 5 for the three pairs.
assert(design.schedules_checked==3 && design.has_runner_up==1);
assert(design.best_indices(1)==2 && design.best_indices(2)==3);
assert(abs(design.information_gain-log(5)/2)<1e-12);
assert(abs(design.runner_up_information-log(2))<1e-12);
display("Selected observation rows",design.best_indices);
display("Information gain in nats",design.information_gain);