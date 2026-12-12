% Rational second-order action with the domain q+1 nonzero.
syms q vel acc jerk snap fifth sixthjet t real;
record spatial=sympoly("variational_jets",acc^2/(2*(1+q)),[q,vel,acc,jerk,snap],
    options(rational_action=1));
assert(spatial.rational_action==1 && spatial.derivative_order==2);
mathdisplay(spatial.value);
mathdisplay(spatial.momenta);
mathdisplay(spatial.denominator_guards);

% A time-dependent third-order action and its explicit time derivative.
record timed=sympoly("variational_jets",jerk^2/(2*(1+t)),[q,vel,acc,jerk,snap,fifth,sixthjet],
    options(rational_action=1,time=t));
assert(timed.derivative_order==3 && timed.time_translation_invariant==0);
mathdisplay(timed.explicit_time_derivative);
mathdisplay(timed.energy_identity_residual);

% Cancellation simplifies the equation while retaining the original q exclusion.
record cancelled=sympoly("variational_jets",q*vel^2/(2*q),[q,vel,acc],
    options(rational_action=1));
assert(cancelled.rational_action==1);
mathdisplay(cancelled.denominator_guards);
