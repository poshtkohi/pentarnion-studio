% Sum and average over a tensor carrying integers larger than binary64 precision.
tensor<bigint,2,2,2> samples=tensor(bigint(0),[2,2,2]);
samples(1,1,1)=bigint("2^100");
samples(2,1,1)=bigint(3);
samples(1,2,2)=bigint(7);
samples(2,2,2)=bigint(8);
tensor<bigint,2,2> column_sums=tensor_reduce(samples,"sum",1);
assert(column_sums(1,1)==bigint("2^100+3"));
assert(column_sums(2,2)==bigint(15));
assert(column_sums(1,2)==bigint(0));

tensor<rational,2> means=tensor_reduce(samples,"mean",[3,1]);
assert(means(1)==rational("(2^100+3)/4"));
assert(means(2)==rational("15/4"));

matrix all_axes=[2,3,1];
tensor grand_mean=tensor_reduce(samples,"mean",all_axes);
assert(ndims(grand_mean)==1 && numel(grand_mean)==1);
assert(grand_mean(1)==rational("(2^100+18)/8"));
mathdisplay(grand_mean(1));