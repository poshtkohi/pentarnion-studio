% A hidden gauge has first column [u;u+1], which defines a rational coordinate graph.
symbolic_matrix coefficients=symexactmatrix("[-1,-1,-1,2;1,0,3,-2;-2,-2,1,2;1,3,1,-2]");
symbolic_matrix rays=symexactmatrix("[1,0;-1,0]");
record r=symadvanced("irregular_riccati_connection",coefficients,options(rays=rays,rational_graph=1,bits=96));
assert(r.outcome=="enclosed" && r.normalization_verified==1 && r.vector_degree==1);
assert(symzero(r.gauge_basis(1,2)-1)=="proved");
assert(symzero(r.gauge_basis(3,1)-1)=="proved");
assert(symtruth(sympredicate("gt",r.value(2,1)-symexact("1772/1000")))=="true");
assert(symtruth(sympredicate("lt",r.value(2,2)-symexact("1773/1000")))=="true");
display(r.text);
