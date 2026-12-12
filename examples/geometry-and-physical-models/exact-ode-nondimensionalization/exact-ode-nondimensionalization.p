syms x real;
symbolic rhs=-3*(x^2);
record scaled=sympoly("nondimensional_ode",rhs,x,
    options(state_scales=symexact("2"),time_scale="1/6",
            initial_state=symexact("6"),observations=(x^2+1)));
assert(scaled.has_value==1);
assert(symzero(scaled.value(1,1)+x^2)=="proved");
assert(symzero(scaled.initial_state(1,1)-3)=="proved");
assert(symzero(scaled.observations(1,1)-4*x^2-1)=="proved");
assert(symzero(scaled.time_scale-1/6)=="proved");
mathdisplay(scaled.value);
mathdisplay(scaled.initial_state);
mathdisplay(scaled.observations);
