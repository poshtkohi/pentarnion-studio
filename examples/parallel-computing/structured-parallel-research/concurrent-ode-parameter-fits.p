% Fit two observed decays with the same native equations and one host budget.
function record fit_decay(matrix observations) {
    ode decay(t,real y;real rate) { y'=-rate*y; }
    vector times=[0,0.13,0.45,0.9,1.4,2.0];
    return odefit(decay,1.0,times,observations,
        options(parameters=options(rate=0.2),fit_parameters="rate",fit_initial=1,
            lower=[0.01,0.1],upper=[3,5],integrator="bdf",jacobian="analytic",rtol=1e-9,atol=1e-11));
}

threads(2);
vector times=[0,0.13,0.45,0.9,1.4,2.0];
matrix observations_a=(2.0*exp(-0.7*times))';
matrix observations_b=(1.5*exp(-0.3*times))';
taskgroup {
    future<record> fit_a=spawn(@fit_decay,observations_a);
    future<record> fit_b=spawn(@fit_decay,observations_b);
    record result_a=await(fit_a);
    record result_b=await(fit_b);
    assert(result_a.converged && result_b.converged);
    assert(abs(result_a.parameters.rate-0.7)<1e-6 && abs(result_a.initial-2.0)<1e-6);
    assert(abs(result_b.parameters.rate-0.3)<1e-6 && abs(result_b.initial-1.5)<1e-6);
    display("Fitted rate and initial value for each dataset",
        result_a.parameters.rate,result_a.initial,result_b.parameters.rate,result_b.initial);
}
threads(0);
