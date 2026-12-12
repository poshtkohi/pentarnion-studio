% Mean-reverting scalar Itô process dX=(1-2X)dt+0.75 dW.
record q=sdesolve_linear(-2,1,0.75,3,options(duration=1,steps=64,paths=4096,seed=2026));
assert(q.status=="completed");
assert(abs(q.analytical_mean-(0.5+2.5*exp(-2)))<1e-12);
assert(abs(q.analytical_variance-0.75^2*(1-exp(-4))/4)<1e-12);
assert(abs(q.sample_mean-q.euler_population_mean)<0.025);
assert(abs(q.sample_variance-q.euler_population_variance)<0.015);
assert(abs(norm(q.terminal-q.coarse_terminal,"fro")/sqrt(q.paths)-q.coarse_fine_rms)<1e-12);
record repeat_prefix=sdesolve_linear(-2,1,0.75,3,options(duration=1,steps=64,paths=1,seed=2026));
assert(repeat_prefix.terminal(1)==q.terminal(1) && repeat_prefix.coarse_terminal(1)==q.coarse_terminal(1));
display("Continuous analytical mean and variance",q.analytical_mean,q.analytical_variance);
display("Fine-grid Euler population mean and variance",q.euler_population_mean,q.euler_population_variance);
display("Simulated mean and sample variance",q.sample_mean,q.sample_variance);
display("Coupled terminal RMS difference",q.coarse_fine_rms);

record stationary_mean=sdesolve_linear(12000,-12000,0,1,
    options(duration=1,steps=2,paths=1,seed=0));
assert(stationary_mean.analytical_mean==1);
record decay_mean=sdesolve_linear(-100,0,0,1,
    options(duration=1,steps=2,paths=1,seed=0));
assert(abs(decay_mean.analytical_mean/exp(-100)-1)<1e-14);
