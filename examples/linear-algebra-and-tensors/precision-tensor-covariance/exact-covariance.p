% Use column-major tensor spelling. Rows are observations.
bigint offset=bigint("1267650600228229401496703205376");
tensor<bigint,3,2> traces=tensor(offset,[3,2]);
traces(2,1)=offset+1;
traces(3,1)=offset+2;
traces(1,2)=1;
traces(2,2)=3;
traces(3,2)=5;

tensor<rational,2,2> sample=tensor_covariance(traces);
tensor<rational,2,2> population=tensor_covariance(traces,"population");
assert(sample(1,1)==1 && sample(1,2)==2 && sample(2,1)==2 && sample(2,2)==4);
assert(population(1,1)==rational("2/3") && population(1,2)==rational("4/3"));
assert(population(2,1)==rational("4/3") && population(2,2)==rational("8/3"));
mathdisplay(sample(1,2));
