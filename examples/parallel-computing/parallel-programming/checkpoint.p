% Run twice from the same source and using the same directory.
% The checkpoint contains exact results and a reproducibility manifest.
use_algebra("A_gamma",gamma=1);
function rational exact_result(integer n) {return rational(n)/rational(2*n+1);}
saved=parcheckpoint(@exact_result,1:6,"rational-batch.json",options(workers=2,grain=1,seed=39));
assert(parat(saved,5)==rational("5/11"));
display(parat(saved,5));