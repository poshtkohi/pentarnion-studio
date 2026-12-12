% Physical time as an additional state of a regular symbolic chart.
syms x z t tau real;
symbolic_model original_flow=symode(x,[x],t);
symbolic_chart coordinate_chart=symcoords(original_flow,"custom",
    options(coordinates=[z],forward=[z],inverse=[x]));
symbolic_model new_flow=symtransform(original_flow,coordinate_chart,
    options(clock_rate=z,time=tau));
mathdisplay(new_flow);

% Root counts on finite physical time and at compactified infinity differ.
record finite_time=sympoly("compactify",x^2,[x;z;t;tau],options(initial=2));
record infinite_time=sympoly("compactify",x,[x;z;t;tau],options(initial=2));
assert(finite_time.evidence=="exact_identity_checked");
assert(infinite_time.evidence=="exact_identity_checked");
mathdisplay(finite_time);
mathdisplay(infinite_time);
