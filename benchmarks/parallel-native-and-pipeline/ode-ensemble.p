% B5. The paired real and nonassociative-algebra candidates have uneven horizons.
algebra Demo=import_algebra("ensemble-algebra.json");

function record integrate_candidate(integer item) {
    ode real_decay(t,real x;real rate) { x'=-rate*x; }
    ode bracketed_decay(t,element<Demo> y;real rate) {
        y'=rate*((Demo.u*Demo.u)*y)-rate*(Demo.u*(Demo.u*y));
    }
    real horizon=0.25+0.125*item;
    real baseline=1.0+0.0625*item;
    real rate=0.2+0.07*item;
    solution real_path=odesolve(real_decay,x=baseline,rate=rate,t0=0,t1=horizon,
        sample_step=0.125,method="bdf",rtol=1e-9,atol=1e-11);
    solution algebra_path=odesolve(bracketed_decay,y=baseline*Demo.v,rate=rate,t0=0,t1=horizon,
        sample_step=0.125,method="bdf",rtol=1e-9,atol=1e-11);
    record real_stats=odestats(real_path);
    record algebra_stats=odestats(algebra_path);
    real terminal=real_path.x(end);
    real algebra_terminal=coeff(algebra_path.y(end),2);
    real expected=baseline*exp(-rate*horizon);
    assert(abs(terminal-expected)<1e-7 && abs(algebra_terminal-expected)<1e-7);
    return options(terminal=terminal,algebra_terminal=algebra_terminal,
        real_steps=real_stats.steps,algebra_steps=algebra_stats.steps);
}

integer benchmark_workers=0;
integer cases=24;
record warm_up=integrate_candidate(1);
if (benchmark_workers>0) { threads(benchmark_workers); }
matrix values=zeros(cases,4);
tic;
if (benchmark_workers==0) {
    for (idx=1:cases) {
        record result=integrate_candidate(idx);
        values(idx,:)=[result.terminal,result.algebra_terminal,result.real_steps,result.algebra_steps];
    }
} else {
    taskbatch<record> batch=parmap(@integrate_candidate,1:cases,
        options(workers=benchmark_workers,schedule="dynamic",grain=1));
    for (idx=1:cases) {
        record result=parat(batch,idx);
        values(idx,:)=[result.terminal,result.algebra_terminal,result.real_steps,result.algebra_steps];
    }
}
real measured=toc();
record activity=parallel_info();
display("MEASURE",measured);
display("ACTIVITY",activity.scheduler_capacity,activity.scheduler_peak);
for (idx=1:cases) { display("RESULT",idx,values(idx,1),values(idx,2),values(idx,3),values(idx,4)); }
