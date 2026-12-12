% B2: compare uniform recurrence work with small independent scalar tasks.
function real uniform_work(integer work_index) {
    real value=work_index*0.002;
    for (step_index=1:65) { value=(value+0.125)/(1.0+0.25*value); }
    return value;
}

function real tiny_work(integer work_index) { return work_index*0.5+2.0; }

integer benchmark_workers=0;
integer uniform_count=96;
integer tiny_count=1024;
assert(uniform_work(1)>0 && tiny_work(1)>0);
matrix uniform_values=zeros(uniform_count,1);
matrix tiny_values=zeros(tiny_count,1);
if (benchmark_workers>0) { threads(benchmark_workers); }

tic;
if (benchmark_workers==0) {
    for (idx=1:uniform_count) { uniform_values(idx)=uniform_work(idx); }
} else {
    taskbatch<real> uniform_batch=parmap(@uniform_work,1:uniform_count,
        options(workers=benchmark_workers,schedule="static",grain=8));
    uniform_values=parvalues(uniform_batch);
}
real uniform_elapsed=toc();
display("TIME uniform",uniform_elapsed);

tic;
if (benchmark_workers==0) {
    for (idx=1:tiny_count) { tiny_values(idx)=tiny_work(idx); }
} else {
    taskbatch<real> tiny_batch=parmap(@tiny_work,1:tiny_count,
        options(workers=benchmark_workers,schedule="static",grain=8));
    tiny_values=parvalues(tiny_batch);
}
real tiny_elapsed=toc();
display("TIME tiny",tiny_elapsed);

if (benchmark_workers>0) {
    record state=parallel_info();
    display("ACTIVITY",state.scheduler_capacity,state.scheduler_peak);
} else { display("ACTIVITY",0,0); }
for (idx=1:uniform_count) { display("RESULT uniform",idx,uniform_values(idx)); }
for (idx=1:tiny_count) { display("RESULT tiny",idx,tiny_values(idx)); }
