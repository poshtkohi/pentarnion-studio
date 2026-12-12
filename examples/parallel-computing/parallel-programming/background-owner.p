% In Studio, the Background Jobs panel retains the job and the source revision.
% In penta-run, the file owns and drains its jobs before exit.
use_algebra("A_gamma",gamma=1);
function integer sum_squares(integer count) {
    integer sum_value=0;
    for (n=1:count) {sum_value=sum_value+n*n;}
    return sum_value;
}
launched=background(@sum_squares,20000);
assert(await(launched)==2666866670000);
display(taskinfo(launched));