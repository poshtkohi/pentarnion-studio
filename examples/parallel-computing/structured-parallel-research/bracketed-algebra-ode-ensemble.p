% Reuse one custom-algebra model over independent parameter rows.
algebra Demo=import_algebra("ensemble-algebra.json");

function record integrate_row(matrix parameters) {
    ode bracketed_flow(t,element<Demo> y;real rate) {
        y'=rate*((Demo.u*Demo.u)*y)-rate*(Demo.u*(Demo.u*y));
    }
    real rate=parameters(1);
    real amplitude=parameters(2);
    solution path=odesolve(bracketed_flow,y=amplitude*Demo.v,rate=rate,
        t0=0,t1=1,sample_step=0.1,method="bdf",rtol=1e-9,atol=1e-11);
    record statistics=odestats(path);
    return options(rate=rate,amplitude=amplitude,terminal=coeff(path.y(end),2),steps=statistics.steps);
}

matrix study=[0.5,1;1.0,2;2.0,3];
taskbatch<record> results=parmap(@integrate_row,study,options(axis="rows",workers=2,error="collect"));
for (idx=1:3) {
    record outcome=parstatus(results,idx);
    assert(outcome.state=="succeeded");
    record row_result=parat(results,idx);
    assert(abs(row_result.terminal-row_result.amplitude*exp(-row_result.rate))<1e-7);
    assert(row_result.steps>0);
    display("Rate, initial coefficient, terminal coefficient and solver steps",
        row_result.rate,row_result.amplitude,row_result.terminal,row_result.steps);
}
