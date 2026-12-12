% The matrices are in reverse coordinate order, so their couplings are below the diagonal.
symbolic_matrix blocks=symexactmatrix("[0,0,0;1,0,0;0,1,0;0,0,0;0,2,0;0,0,4]");
symbolic_matrix rays=symexactmatrix("[1,0;-1,0]");
record r=symadvanced("irregular_auto_connection",blocks,options(rays=rays,bits=96));
assert(r.normal_form_outcome=="verified_constant_flag" && r.outcome=="enclosed");
assert(symzero(r.gauge_real(3,1)-1)=="proved");
assert(symtruth(sympredicate("gt",r.value(3,1)-symexact("1570/1000")))=="true");
assert(symtruth(sympredicate("lt",r.value(3,2)-symexact("1571/1000")))=="true");
display(r.text);

% Both coefficient blocks split, but their only invariant lines differ.
symbolic_matrix incompatible=symexactmatrix("[0,1;0,0;0,0;1,0]");
record absent=symadvanced("irregular_auto_connection",incompatible,options(rays=rays));
assert(absent.normal_form_outcome=="no_common_flag_over_Qi");
display(absent.text);
