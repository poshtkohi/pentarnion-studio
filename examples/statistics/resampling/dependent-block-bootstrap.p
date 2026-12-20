% Preserve adjacent samples when resampling ordered, dependent observations.
% The length of 3 is an illustrative modelling choice, not a fitted optimum.
native function real shifted_mean(matrix<1,8> values,real offset){
    matrix<1,1> total=sum(values);
    return total(1)/8+offset;
}
vector observed=[1,1.2,1.1,1.4,1.3,1.5,1.6,1.4];
record blocks=bootstrap(observed,options(statistic=shifted_mean,
    parameters=options(offset=0),method="moving_block",block_length=3,
    replicates=128,confidence=0.95,seed=42,threads=2));
assert(abs(blocks.original-1.3125)<1e-12);
assert(blocks.block_length==3 && blocks.seed==42);

% The identical seed and block scheme keep the same resampled observations.
% Changing a trailing scalar parameter reuses the compiled statistic.
record shifted=bootstrap(observed,options(statistic=shifted_mean,
    parameters=options(offset=1),method="moving_block",block_length=3,
    replicates=128,confidence=0.95,seed=42,threads=1));
assert(shifted.cache_key==blocks.cache_key);
assert(abs(shifted.original-blocks.original-1)<1e-12);
assert(norm((shifted.estimates-1)-blocks.estimates)<1e-11);
assert(abs(shifted.lower-blocks.lower-1)<1e-12);
assert(abs(shifted.upper-blocks.upper-1)<1e-12);
display("Observed statistic:",blocks.original);
display("Moving-block percentile interval:",blocks.lower,blocks.upper);
display("Shared compiled callback:",blocks.cache_key);