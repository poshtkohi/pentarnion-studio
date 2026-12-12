% Sample exact geometric Itô transitions from independently seeded paths.
record sample=sdesolve_geometric(.25,.3,2,options(duration=1.5,steps=8,paths=512,seed=2026));
assert(sample.status=="completed" && sample.method=="exact_geometric_ito_transitions");
assert(size(sample.values,1)==9 && size(sample.values,2)==512);
assert(sample.t(1)==0 && sample.t(end)==1.5);
real expected_mean=2*exp(.25*1.5);
real expected_second=4*exp((2*.25+.3*.3)*1.5);
assert(abs(sample.analytical_mean-expected_mean)<1e-13);
assert(abs(sample.analytical_variance-(expected_second-expected_mean^2))<1e-13);
assert(abs(log(sample.values(end,1)/2)-((.25-.3*.3/2)*1.5+.3*sample.brownian_terminal(1)))<1e-13);
record repeat=sdesolve_geometric(.25,.3,2,options(duration=1.5,steps=8,paths=1,seed=2026));
assert(sample.terminal(1)==repeat.terminal(1) && repeat.sample_variance_available==0);
record zero=sdesolve_geometric(.25,.3,0,options(duration=1.5,steps=4,paths=1,seed=3));
assert(zero.terminal(1)==0 && zero.analytical_variance==0);
display("Sample and exact terminal mean: ",sample.sample_mean," ",sample.analytical_mean);
display("Sample and exact terminal variance: ",sample.sample_variance," ",sample.analytical_variance);
