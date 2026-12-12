syms x z t real;

% Supply a polynomial continuation and independently check the DDE on both sides of its history junction.
symbolic lag=t^2+rational("3/16")+(x-1-t)/5;
symbolic q=t-lag;
symbolic before=1+q+q^2;
symbolic after=1+q;
symbolic field=1+(z-before)*(z-after);
record cert=sympoly("certified_polynomial_delay_events",field,x,options(
    time=t,delayed=z,history=1+t+t^2,continuation=1+t,lag=lag,history_lower=rational("-1/4"),
    upper=1,sources=[0;rational("1/32");rational("1/16")],bits=28));
assert(cert.witness_verified==1 && cert.prescribed_history_used==1 && cert.continuation_used==1);
assert(cert.event_count==5);
assert(symzero(cert.value(3,5)-2)=="proved");
mathdisplay(cert.value);

% The same continuation cannot be certified for an equation that only matches the prescribed past.
record bad=sympoly("certified_polynomial_delay_events",1+z-before,x,options(
    time=t,delayed=z,history=1+t+t^2,continuation=1+t,lag=lag,history_lower=rational("-1/4"),
    upper=1,sources=0));
assert(bad.witness_verified==0 && bad.verification=="continuation_residual_failed");
