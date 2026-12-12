% Eliminate a hidden state from a nonlinear observation and forced dynamics.
syms x u u1 u2 y y1 y2 real;
record forced = sympoly("differential_eliminate",[u*x;x^2],x,
    options(jets=[y,y1,y2],input_jets=[u,u1,u2]));
assert(forced.outcome=="certified_relations");
assert(forced.derivative_order==2);
record forced_check = sympoly("reduce",y2-2*u1*y-4*u^2*y,
    [u;u1;u2;y;y1;y2],options(rhs=forced.value));
assert(symzero(forced_check.value)=="proved");
mathdisplay(forced.value);

% The original domain keeps x != 0 and x != 1 despite cancellation.
record pole_report = sympoly("differential_eliminate",[1/x+(x-1)/(x-1)-1;x],x,
    options(jets=[y,y1]));
assert(pole_report.outcome=="certified_relations");
record rational_check = sympoly("reduce",y*y1-1,[y;y1],options(rhs=pole_report.value));
assert(symzero(rational_check.value)=="proved");
mathdisplay(pole_report.value);
display(pole_report.domain_conditions);

% Eliminate all five coefficients of a damped Pentarnion from its squared norm.
syms p0 p1 p2 p3 p4 real;
record decay_law = sympoly("differential_eliminate",
    [-p0;-p1;-p2;-p3;-p4;p0^2+p1^2+p2^2+p3^2+p4^2],
    [p0;p1;p2;p3;p4], options(jets=[y,y1,y2]));
assert(decay_law.outcome=="certified_relations");
record decay_check = sympoly("reduce",y2-4*y,[y;y1;y2],options(rhs=decay_law.value));
assert(symzero(decay_check.value)=="proved");
mathdisplay(decay_law.value);
