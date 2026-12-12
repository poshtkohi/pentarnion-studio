% B6. Each candidate estimates a real decay and uses an independent dense backend.
function record fit_and_multiply(integer item) {
    ode decay(t,real y;real rate) { y'=-rate*y; }
    vector times=[0,0.13,0.45,0.9,1.4,2.0];
    real expected_rate=0.22+0.035*item;
    real expected_amplitude=1.3+0.03*item;
    matrix observations=(expected_amplitude*exp(-expected_rate*times))';
    record model=odefit(decay,1.0,times,observations,
        options(parameters=options(rate=0.2),fit_parameters="rate",fit_initial=1,
            lower=[0.01,0.1],upper=[3,5],integrator="bdf",jacobian="analytic",rtol=1e-9,atol=1e-11,threads=1));
    matrix identity=eye(48);
    matrix left=(1.0+0.125*item)*identity;
    matrix right=2.0*identity;
    matrix result=matmul(left,right,options(threads=1));
    assert(model.converged && abs(model.parameters.rate-expected_rate)<1e-6);
    assert(abs(model.initial-expected_amplitude)<1e-6);
    assert(norm(result-(2.0+0.25*item)*identity,"fro")<1e-11);
    return options(rate=model.parameters.rate,amplitude=model.initial,diagonal=result(1,1));
}

integer benchmark_workers=0;
integer cases=12;
record warm_up=fit_and_multiply(1);
if (benchmark_workers>0) { threads(benchmark_workers); }
matrix values=zeros(cases,3);
tic;
if (benchmark_workers==0) {
    for (idx=1:cases) {
        record result=fit_and_multiply(idx);
        values(idx,:)=[result.rate,result.amplitude,result.diagonal];
    }
} else {
    taskbatch<record> batch=parmap(@fit_and_multiply,1:cases,
        options(workers=benchmark_workers,schedule="dynamic",grain=1));
    for (idx=1:cases) {
        record result=parat(batch,idx);
        values(idx,:)=[result.rate,result.amplitude,result.diagonal];
    }
}
real measured=toc();
record activity=parallel_info();
display("MEASURE",measured);
display("ACTIVITY",activity.scheduler_capacity,activity.scheduler_peak);
for (idx=1:cases) { display("RESULT",idx,values(idx,1),values(idx,2),values(idx,3)); }
