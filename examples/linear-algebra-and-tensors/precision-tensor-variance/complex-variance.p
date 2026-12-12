% The spread of a complex-valued experiment is a real squared magnitude.
mpreal offset=mpreal("1e80",130);
tensor<mpreal,3> traces=tensor(offset,[3]);
traces(1)=offset-1;
traces(3)=offset+1;
tensor<mpreal,1> point_variance=tensor_reduce(traces,"variance",1);
assert(point_variance(1)==mpreal("2/3",130));

tensor<mpcomplex,2> complex_traces=tensor((mpcomplex("1+I",100),mpcomplex("3-3*I",100)),[2],"mpcomplex");
tensor<mpreal,1> complex_variance=tensor_reduce(complex_traces,"sample_variance",1);
assert(complex_variance(1)==10);
mathdisplay(point_variance(1));
mathdisplay(complex_variance(1));