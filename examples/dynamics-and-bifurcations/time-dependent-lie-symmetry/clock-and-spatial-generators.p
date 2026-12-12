% Explicit time, with a state-dependent time component.
syms x t a real;
record translation=sympoly("verify_lie_symmetry",t,x,
    options(time=t,generator=t*x+1,time_component=x));
assert(translation.outcome=="verified_point_symmetry" && translation.symmetry_verified==1);
assert(translation.nonzero_characteristic==1 && symzero(translation.characteristic(1)-1)=="proved");
assert(symzero(translation.value(1))=="proved");
mathdisplay(translation.characteristic);

% One wrong derivative changes the exact signed residual.
record wrong=sympoly("verify_lie_symmetry",t,x,options(time=t,generator=t*x+t,time_component=x));
assert(wrong.outcome=="nonzero_determining_residual" && wrong.symmetry_verified==0);
assert(symzero(wrong.value(1)-1)=="proved");
mathdisplay(wrong.value);

% A generator tangent to the original trajectories has zero characteristic.
record tangent=sympoly("verify_lie_symmetry",t,x,options(time=t,generator=t*x,time_component=x));
assert(tangent.outcome=="verified_tangent_generator" && tangent.nonzero_characteristic==0);

% Rational clock scaling retains t != 0 in the verified domain.
record scaling=sympoly("verify_lie_symmetry",x/t,x,options(time=t,generator=0,time_component=t));
assert(scaling.outcome=="verified_point_symmetry" && scaling.domain_conditions!="[]");
display(scaling.domain_conditions);
