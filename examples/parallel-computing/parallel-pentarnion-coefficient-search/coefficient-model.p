% The same checked model and row generator are used by the script and worksheet.
ode coefficient_flow(t,pentarnion state;real decay_rate,real rotation) {
    state'=-decay_rate*state+rotation*(i*state-state*i);
}

function record integrate_candidate(integer row_id,integer mixed) {
    pentarnion initial=1+i-0.5*j+0.25*k+0.125*ell;
    real band=row_id-8*floor((row_id-1)/8);
    real decay_rate=0.75+0.00002*row_id;
    real rotation=0;
    if (mixed) {
        decay_rate=0.5+0.125*band;
        rotation=0.25*band;
        if (band==7) { decay_rate=20; rotation=5; }
        if (band==8) { decay_rate=40; rotation=8; }
    }
    solution flow=odesolve(coefficient_flow,state=initial,decay_rate=decay_rate,rotation=rotation,
        t0=0,t1=1,sample_step=0.125,method="bdf",rtol=1e-9,atol=1e-11);
    record work=odestats(flow);
    pentarnion endpoint=flow.state(end);
    matrix trace=[];
    if (row_id<=4) {
        trace=zeros(9,2);
        for (sample=1:9) {
            trace(sample,1)=flow.t(sample);
            trace(sample,2)=coeff(flow.state(sample),0);
        }
    }
    if (mixed==0) { assert(norm2(endpoint-exp(-decay_rate)*initial)<1e-14); }
    return options(row=row_id,coefficients=[decay_rate,rotation],status="succeeded",
        endpoint=endpoint,steps=work.steps,rhs_evaluations=work.rhs_evaluations,trajectory=trace);
}
