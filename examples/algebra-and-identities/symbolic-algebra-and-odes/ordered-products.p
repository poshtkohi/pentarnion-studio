use_algebra("A_gamma",gamma=1);
pentarnion A;
pentarnion B;
pentarnion C;
% Six quadratic words in A and B, with C used once in each word.
word1 = (C*A)*B;
word2 = C*(A*B);
word3 = (A*C)*B;
word4 = A*(C*B);
word5 = (A*B)*C;
word6 = A*(B*C);

pentarnion a = 1+i-j;
pentarnion b = 2*j+k;
pentarnion c = i+ell;
record bindings = options(A_0=1,A_1=1,A_2=-1,A_3=0,A_4=0,
    B_0=0,B_1=0,B_2=2,B_3=1,B_4=0,C_0=0,C_1=1,C_2=0,C_3=0,C_4=1);
assert(norm2(symnumeric(word1,bindings)-(c*a)*b)<1e-22);
assert(norm2(symnumeric(word2,bindings)-c*(a*b))<1e-22);
assert(norm2(symnumeric(word3,bindings)-(a*c)*b)<1e-22);
assert(norm2(symnumeric(word4,bindings)-a*(c*b))<1e-22);
assert(norm2(symnumeric(word5,bindings)-(a*b)*c)<1e-22);
assert(norm2(symnumeric(word6,bindings)-a*(b*c))<1e-22);
associator_result = expand(symcomponents(word1-word2));
associator_result
