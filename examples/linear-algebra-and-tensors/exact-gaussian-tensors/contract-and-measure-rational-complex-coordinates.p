gaussian_rational z=gaussian_rational(rational("1/2"),rational("1/3"));
assert(realpart(z)==rational("1/2") && imagpart(z)==rational("1/3"));
assert(z*conj(z)==rational("13/36"));
assert(1/z==gaussian_rational("18/13-I*12/13"));
tensor<gaussian_rational,2,2> observations=tensor((
    gaussian_rational("1+I"),gaussian_rational("3-I"),2,gaussian_rational("4+2*I")),
    [2,2],"gaussian_rational");
tensor<gaussian_rational,2,2> C=tensor_covariance(observations,"population");
assert(C(1,1)==2 && C(2,2)==2);
assert(C(1,2)==gaussian_rational("2*I") && C(2,1)==conj(C(1,2)));
tensor<rational,2> m4=tensor_moment(observations,4,1);
assert(m4(1)==4 && m4(2)==4);
tensor<gaussian_rational,1> left=tensor(z,[1]);
tensor<rational,1> right=tensor(rational("2/3"),[1]);
tensor<gaussian_rational,1> contracted=tensor_contract(left,right,1,1);
assert(contracted(1)==gaussian_rational("1/3+I*2/9"));
mathdisplay(contracted(1));
