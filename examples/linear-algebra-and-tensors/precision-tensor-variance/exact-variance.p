% Exact dispersion around an offset well beyond binary64 integer precision.
tensor<bigint,3,2> observations=tensor((
    bigint("2^100"),bigint("2^100+1"),bigint("2^100+2"),
    bigint(4),bigint(4),bigint(4)),[3,2],"bigint");
tensor<rational,2> population=tensor_reduce(observations,"variance",1);
tensor<rational,2> samples=tensor_reduce(observations,"sample_variance",1);
assert(population(1)==rational("2/3") && population(2)==0);
assert(samples(1)==1 && samples(2)==0);
mathdisplay(population(1));
mathdisplay(samples(1));