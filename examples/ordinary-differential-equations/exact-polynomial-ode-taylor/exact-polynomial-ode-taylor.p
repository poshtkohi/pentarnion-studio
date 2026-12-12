% Compute exact local coefficients of a time-dependent polynomial IVP.
syms x y t real;
symbolic_matrix initial_state=symexactmatrix("[4;-1]");
record local_series=sympoly("ode_taylor",[y;2*t],[x;y;t],options(initial=initial_state,non_autonomous=1,t0=1,degree=5));
assert(local_series.outcome=="verified_coefficients" && local_series.verified_orders==5);
assert(evalf(local_series.value(1,1))==4 && evalf(local_series.value(1,2))==-1);
assert(evalf(local_series.value(1,3))==1);
assert(symtruth(sympredicate("eq",3*local_series.value(1,4)-1))=="true");
assert(evalf(local_series.value(2,3))==1);
mathdisplay(local_series.value);
