syms x y z w real;
symbolic f=x*y-z^2;

% The doubled quadratic cone and an independent line share coordinates.
record doubled=sympoly("modular_primary_decompose",[x*f^2;y*f^2],[x;y;z],options(prime=2));
assert(doubled.complete==1 && doubled.component_count==2 && doubled.krull_dimension==2);
assert(doubled.decomposition_method=="coupled_saturation_and_graph_charts");
mathdisplay(doubled.value);
mathdisplay(doubled.radical_components);

% The twisted-cubic cone remains prime over GF(2) in a different monomial order.
record twisted=sympoly("modular_primary_decompose",[x*z-y^2;x*w-y*z;y*w-z^2],
    [x;y;z;w],options(prime=2,order="grevlex"));
assert(twisted.complete==1 && twisted.component_count==1 && twisted.krull_dimension==2);
mathdisplay(twisted.value);

% An independently certified graph over the largest admitted prime.
record large_prime_graph=sympoly("modular_primary_decompose",[x*y-1;z*x],
    [x;y;z;w],options(prime=2147483647));
assert(large_prime_graph.complete==1 && large_prime_graph.component_count==1);
assert(large_prime_graph.krull_dimension==2);
mathdisplay(large_prime_graph.radical_components);
