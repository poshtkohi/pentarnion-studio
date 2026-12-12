% Exact mixed-domain contraction and a point sum sensitive to accumulation order.
tensor<bigint,1,2> big=tensor((bigint("2^100"),bigint(3)),[1,2],"bigint");
tensor<rational,2,1> ratios=tensor((rational("1/3"),rational("1/7")),[2,1],"rational");
tensor<rational,1,1> exact=matmul(big,ratios);
assert(exact(1,1)==rational("2^100/3+3/7"));

tensor<bigint,1,3> ordered=tensor((bigint("1e60"),bigint(1),bigint("-1e60")),[1,3],"bigint");
tensor<mpreal,3,1> high=tensor(mpreal("1",100),[3,1]);
tensor<mpreal,3,1> low=tensor(mpreal("1",20),[3,1]);
tensor<mpreal,1,1> kept=matmul(ordered,high);
tensor<mpreal,1,1> rounded=matmul(ordered,low);
assert(kept(1,1)==1 && rounded(1,1)==0);
mathdisplay(exact(1,1));
mathdisplay(kept(1,1));
