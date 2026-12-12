tensor<gaussian_rational,2,2> values=tensor((
    gaussian_rational("1+I"),gaussian_rational("3-I"),2,4),[2,2],"gaussian_rational");
tensor<rational,2> weights=tensor((rational("1/2"),rational("3/2")),[2],"rational");
tensor<gaussian_rational,2> means=tensor_weighted_reduce(values,weights,"mean",1);
tensor<rational,2> weighted_spread=tensor_weighted_reduce(values,weights,"variance",1);
assert(means(1)==gaussian_rational("5/2-I/2") && means(2)==rational(7,2));
assert(weighted_spread(1)==rational(3,2) && weighted_spread(2)==rational(3,4));
tensor<bigint,4> selected=tensor((bigint("0"),1,3,0),[4],"bigint");
tensor<gaussian_rational,1> pooled=tensor_weighted_reduce(values,selected,"mean",[2,1]);
assert(pooled(1)==gaussian_rational("9/4-I/4"));
mathdisplay(means(1));
mathdisplay(weighted_spread(1));
