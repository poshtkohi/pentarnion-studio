clc;
clear;

% The original point is stationary: x'=0 and y'=0. The chart itself moves.
syms t x y u v real;
stationary = symode(symexact([0;0]), [x;y], t);
moving_chart = symcoords(stationary, "custom", options(
    coordinates=[u;v], forward=[u+2*t;v-3*t], inverse=[x-2*t;y+3*t], time=t));
moving_model = symtransform(stationary, moving_chart);
moving_model

% The exact residual is zero for u(t)=1-2*t and v(t)=4+3*t.
trajectory_residual = symresidual(moving_model, [1-2*t;4+3*t]);
trajectory_residual

% Follow the actual chart in both directions at one time.
matrix point = symmap(moving_chart, options(u=1, v=4, t=0.5));
matrix recovered = symmap(moving_chart, options(x=2, y=2.5, t=0.5), "inverse");
assert(abs(point(1)-2)<1e-12);
assert(abs(point(2)-2.5)<1e-12);
assert(abs(recovered(1)-1)<1e-12);
assert(abs(recovered(2)-4)<1e-12);
display("Original and recovered chart coordinates", point, recovered);
