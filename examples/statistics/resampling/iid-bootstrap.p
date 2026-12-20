% Sample-mean uncertainty under independent and identically distributed sampling.
matrix measurements=[1,2,3,4,5];
record result=bootstrap(measurements,options(method="iid",replicates=256,
    seed=19,statistic="mean",confidence=0.95,interval="percentile"));
record replay=bootstrap(measurements,options(method="iid",replicates=256,
    seed=19,statistic="mean",confidence=0.95,interval="percentile"));
assert(result.seed==19 && result.replicates==256);
assert(abs(result.original-3)<1e-12);
assert(norm(result.estimates-replay.estimates)==0);
assert(result.lower>=1 && result.upper<=5 && result.lower<=result.upper);
assert(result.standard_error>0);

% Every bootstrap replicate of constant data has exactly the same mean.
record constant_draws=bootstrap([4,4,4,4],options(method="iid",replicates=32,
    seed=19,statistic="mean",interval="basic"));
assert(abs(constant_draws.original-4)<1e-12);
assert(abs(constant_draws.lower-4)<1e-12 && abs(constant_draws.upper-4)<1e-12);
assert(constant_draws.standard_error==0);
display("Original mean:",result.original);
display("Bootstrap standard error:",result.standard_error);
display("Seeded percentile interval:",result.lower,result.upper);
display("Constant-data interval:",constant_draws.lower,constant_draws.upper);