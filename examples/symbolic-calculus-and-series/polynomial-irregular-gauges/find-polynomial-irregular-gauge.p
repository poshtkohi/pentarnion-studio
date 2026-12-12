% This coefficient family has no common constant eigenline.
% Its exact polynomial gauge recovers a Gaussian connection.
symbolic_matrix A=symexactmatrix("[0,1,0;1,0,0;1,0,1;0,1,0]");
symbolic_matrix rays=symexactmatrix("[1,0;-1,0]");
record connection=symadvanced("irregular_riccati_connection",A,options(rays=rays,bits=80));
assert(connection.outcome=="enclosed" && connection.normalization_verified==1);
assert(connection.graph_degree==1 && connection.basis_swapped==0);
assert(symzero(connection.gauge_coordinates(2)-1)=="proved");
assert(symtruth(sympredicate("gt",connection.value(2,1)-symexact("1772453/1000000")))=="true");
assert(symtruth(sympredicate("lt",connection.value(2,2)-symexact("1772454/1000000")))=="true");

% The Airy system has no polynomial invariant graph in either coordinate chart.
symbolic_matrix airy=symexactmatrix("[0,0;1,0;0,1;0,0]");
record absent=symadvanced("irregular_riccati_connection",airy,options(rays=rays));
assert(absent.outcome=="no_polynomial_invariant_graph");
display(connection.normalization_method);
