% B4: a large shared snapshot and one validated disjoint output slot per iteration.
function real aggregate_row(matrix field,integer row_index) {
    real accumulator=0.0;
    for (column_index=1:48) {
        accumulator=accumulator+field(row_index,column_index)/(column_index+row_index);
    }
    return accumulator;
}

integer benchmark_workers=0;
integer vectors_count=128;
matrix field=ones(2048,96);
matrix results=zeros(vectors_count,1);
assert(aggregate_row(field,1)>0);
if (benchmark_workers>0) { threads(benchmark_workers); }
tic;
if (benchmark_workers==0) {
    for (idx=1:vectors_count) { results(idx)=aggregate_row(field,1+(idx-1)*16); }
} else {
    parfor (idx=1:vectors_count,options(workers=benchmark_workers,schedule="static",grain=8)) {
        results(idx)=aggregate_row(field,1+(idx-1)*16);
    }
}
real elapsed=toc();
display("TIME disjoint",elapsed);
if (benchmark_workers>0) {
    record state=parallel_info();
    display("ACTIVITY",state.scheduler_capacity,state.scheduler_peak);
} else { display("ACTIVITY",0,0); }
for (idx=1:vectors_count) { display("RESULT disjoint",idx,results(idx)); }
