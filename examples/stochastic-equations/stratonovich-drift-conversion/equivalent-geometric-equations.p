% dX = .125 X dt + .5 X o dW has Itô drift .25 X.
matrix noise_terms=[0,.5];
record stratonovich_run=sdesolve_ito_refine([0,.125],noise_terms,1,options(
    duration=1,fine_steps=64,paths=64,seed=1703,threads=1,
    method="milstein",interpretation="stratonovich"));
record ito_run=sdesolve_ito_refine([0,.25],noise_terms,1,options(
    duration=1,fine_steps=64,paths=64,seed=1703,threads=2,method="milstein"));
assert(stratonovich_run.interpretation=="stratonovich");
assert(stratonovich_run.ito_drift_coefficients(2)==.25 && stratonovich_run.drift_coefficients(2)==.125);
assert(norm(stratonovich_run.brownian_terminal-ito_run.brownian_terminal,"fro")==0);
assert(norm(stratonovich_run.terminal-ito_run.terminal,"fro")==0);
assert(abs(stratonovich_run.reference_mean-exp(.25))<1e-12);
real first_w=stratonovich_run.brownian_terminal(1);
assert(abs(stratonovich_run.reference_terminal(1)-exp(.125+.5*first_w))<1e-12);

% The converted drift has all terms through degree eleven when diffusion has degree six.
record high_degree=sdesolve_ito_refine(0,[0,0,0,0,0,0,.125],.125,options(
    duration=.125,fine_steps=4,paths=8,seed=1703,interpretation="stratonovich"));
assert(high_degree.ito_drift_coefficients(12)==.046875);
display("Original and effective Itô drift",stratonovich_run.drift_coefficients,stratonovich_run.ito_drift_coefficients);
display("Geometric analytical mean",stratonovich_run.reference_mean);
