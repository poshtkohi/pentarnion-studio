% B1: arithmetic and control flow in ordinary interpreted functions.
function real signal_recurrence(integer batch_index) {
    real coefficient=0.08+batch_index*0.001;
    real state=0.1;
    real sum_squares=0.0;
    for (step_index=1:400) {
        state=(state+coefficient)/(1.0+0.7*state*state);
        if (state>0.3) { state=state-0.02; }
        sum_squares=sum_squares+state*state;
    }
    return sum_squares;
}

integer benchmark_workers=0;
integer cases=16;
real warm_up=signal_recurrence(1);
assert(warm_up>0);
matrix values=zeros(cases,1);
if (benchmark_workers>0) { threads(benchmark_workers); }
tic;
if (benchmark_workers==0) {
    for (idx=1:cases) { values(idx)=signal_recurrence(idx); }
} else {
    taskbatch<real> tasks=parmap(@signal_recurrence,1:cases,
        options(workers=benchmark_workers,schedule="dynamic",grain=1));
    values=parvalues(tasks);
}
real elapsed=toc();
display("B1TIME",elapsed);
if (benchmark_workers>0) {
    record activity=parallel_info();
    display("B1ACTIVITY",activity.scheduler_capacity,activity.scheduler_peak);
} else { display("B1ACTIVITY",0,0); }
for (idx=1:cases) { display("B1RESULT",idx,values(idx)); }
threads(0);
