syms t x z w r s real;

% One fixed lag and one state-dependent lag. The slope enters nonlinearly.
% The manufactured solution x(t)=1+t is used only to check the result.
symbolic F=1+(r-1)^2/16+(s-1)^2/32+(z-w-1/4)^2/64;
record proof=sympoly("certify_neutral_delay",F,x,options(time=t,delayed=[z;w],
    delayed_derivatives=[r;s],history=1+t,lag=[rational("1/4");1/2+(x-1-t)/16],
    history_lower=rational("-3/4"),upper=rational("3/4"),step=rational("1/16")));
assert(proof.trajectory_complete==1 && proof.slab_count==12 && proof.lag_count==2);
assert(proof.proved_until=="3/4");
assert(evalf(proof.value(12,3))<=1.6875 && evalf(proof.value(12,4))>=1.75);
assert(evalf(proof.value(12,5))<=1 && evalf(proof.value(12,6))>=1);
display("Time of last rigorous bound",proof.proved_until);
mathdisplay([proof.value(12,3),proof.value(12,4)]);

% This lag eventually demands history before the supplied start.
record short_history=sympoly("certify_neutral_delay",1+(r-1)^2/32,x,
    options(time=t,delayed=z,delayed_derivatives=r,history=1+t,lag=1/2+2*t,
        history_lower=rational("-3/4"),upper=rational("1/2"),step=rational("1/8")));
assert(short_history.trajectory_complete==0 && short_history.slab_count==2);
assert(short_history.proved_until=="1/4");
display("History-limited verified prefix",short_history.proved_until);
