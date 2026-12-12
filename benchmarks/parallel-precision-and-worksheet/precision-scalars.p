% B7: independent exact rational values and multiprecision roots.
function rational exact_term(integer n){return rational(n)/rational(2*n+1);}
function mpreal root_term(integer n){
    integer digits=60+5*n;
    mpreal number=mpreal(n,digits);
    mpreal result=sqrt(number);
    assert(abs(result*result-number)<mpreal("1e-55",digits));
    return result;
}
integer benchmark_workers=0;
assert(exact_term(1)==rational("1/3") && evalf(root_term(2))>1);
tic;
if(benchmark_workers==0) {
    for(n=1:8) {display("B7RESULT",n,evalf(exact_term(n)),evalf(root_term(n)));}
} else {
    batch_exact=parmap(@exact_term,1:8,options(workers=benchmark_workers));
    batch_mp=parmap(@root_term,1:8,options(workers=benchmark_workers));
    for(n=1:8) {display("B7RESULT",n,evalf(parat(batch_exact,n)),evalf(parat(batch_mp,n)));}
}
display("B7TIME",toc());