% Couple Euler and Milstein studies to the exact geometric solution.
matrix drift_terms=[0,.15];
matrix diffusion_terms=[0,.45];
record euler_study=sdesolve_ito_refine(drift_terms,diffusion_terms,1,options(
    duration=1,fine_steps=128,paths=256,seed=609,threads=1,method="euler"));
record milstein_study=sdesolve_ito_refine(drift_terms,diffusion_terms,1,options(
    duration=1,fine_steps=128,paths=256,seed=609,threads=2,method="milstein"));
assert(milstein_study.reference_available==1 && milstein_study.strong_order_available==1);
assert(abs(milstein_study.reference_mean-exp(.15))<1e-12);
assert(euler_study.brownian_terminal(17)==milstein_study.brownian_terminal(17));
assert(milstein_study.reference_errors(3,1)<euler_study.reference_errors(3,1));
assert(milstein_study.reference_errors(3,1)<milstein_study.reference_errors(2,1));
display("Euler and Milstein estimated strong orders",euler_study.strong_order,milstein_study.strong_order);
display("Milstein RMS, signed mean difference, and standard error",milstein_study.paired);

% Reproduce paths 17–20 in a separate call using the path provenance.
record slice=sdesolve_ito_refine(milstein_study.drift_coefficients,milstein_study.diffusion_coefficients,
    milstein_study.initial,options(duration=milstein_study.duration,fine_steps=milstein_study.fine_steps,
    paths=4,first_path=17,seed=milstein_study.seed,threads=1,method=milstein_study.method));
assert(slice.terminal(1,3)==milstein_study.terminal(17,3));
assert(slice.terminal(4,3)==milstein_study.terminal(20,3));

% A genuinely nonlinear diffusion uses the analytic polynomial derivative in Milstein.
record nonlinear_study=sdesolve_ito_refine(.25,[.25,.25,.125],.5,options(
    duration=.125,fine_steps=4,paths=16,seed=1,method="milstein"));
real w=nonlinear_study.brownian_terminal(1);
real expected=.5+.25*.125+.40625*w+(.40625*.375/2)*(w*w-.125);
assert(nonlinear_study.reference_available==0);
assert(abs(nonlinear_study.terminal(1,1)-expected)<1e-12);
