% Contract the middle axis of a rank-three tensor against the last axis of a matrix.
tensor<bigint,2,3,2> a=tensor(bigint(0),[2,3,2]);
tensor<rational,2,3> b=tensor(rational(0),[2,3]);
a(2,2,1)=bigint("2^100");
a(1,3,2)=bigint(7);
b(1,2)=rational("1/3");
b(2,3)=rational("1/2");
tensor<rational,2,2,2> c=tensor_contract(a,b,2,2);
assert(c(2,1,1)==rational("2^100/3"));
assert(c(1,2,2)==rational("7/2"));
assert(c(1,1,2)==0 && c(2,2,1)==0);

% Paired axes can be listed in different orders in the two operands.
tensor<rational,2,2,3> paired=tensor(rational(0),[2,2,3]);
paired(1,2,2)=rational("1/5");
paired(2,1,3)=rational("2/3");
tensor<rational,2,2> product=tensor_contract(a,paired,[3,2],[1,3]);
assert(product(2,2)==rational("2^100/5"));
assert(product(1,1)==rational("14/3"));
assert(product(1,2)==0 && product(2,1)==0);

% Keep dynamic axis values and full contractions in the same typed interface.
integer selected_axis=1;
tensor<bigint,3> v=tensor(bigint(4),[3]);
tensor<rational,3> w=tensor((rational("1/2"),rational("1/3"),rational("1/6")),[3],"rational");
tensor contracted_scalar=tensor_contract(v,w,selected_axis,1);
assert(contracted_scalar(1)==4);
mathdisplay(c(2,1,1));
mathdisplay(c(1,2,2));
mathdisplay(contracted_scalar(1));