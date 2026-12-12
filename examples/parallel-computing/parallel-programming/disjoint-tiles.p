% Indexed batches retain their input ordering, independent of workers.
use_algebra("A_gamma",gamma=1);
function integer square(integer n) {return n*n;}
function integer add(integer a,integer b){return a+b;}
squares=parmap(@square,1:6,options(workers=2,schedule="guided",grain=2,seed=27));
assert(parat(squares,4)==16);
assert(parfold(@add,squares,0,options(mode="fixed_tree"))==91);
matrix running=parscan(@add,squares,0,options(mode="inclusive"));
assert(running(6)==91);
matrix grid=zeros(6,5);
parfor (n=1:6,options(workers=2,grain=2)) {
    grid(n,1:2:5)=[n,n*n,2*n];
}
assert(grid(4,2)==0 && grid(4,3)==16 && grid(6,5)==12);
display("Ordered squares: ",parvalues(squares));
display("Disjoint tiles: ",grid);