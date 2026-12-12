% Project along the first and third axes of exactly represented measurements.
bigint reference=bigint("1267650600228229401496703205376");
tensor<bigint,2,3,2> observed=tensor(reference,[2,3,2]);
observed(2,1,1)=reference+3;
tensor<rational,2,3,2> even_projection=tensor_symmetry(observed,[1,3],"symmetric");
tensor<rational,2,3,2> odd_projection=tensor_symmetry(observed,[1,3],"alternating");
assert(even_projection(2,1,1)==reference+rational("3/2"));
assert(even_projection(1,1,2)==even_projection(2,1,1));
assert(odd_projection(2,1,1)==rational("3/2") && odd_projection(1,1,2)==rational("-3/2"));
assert(odd_projection(2,1,2)==0);
assert(even_projection(2,1,1)+odd_projection(2,1,1)==reference+3);
mathdisplay(even_projection(2,1,1));
mathdisplay(odd_projection(2,1,1));
