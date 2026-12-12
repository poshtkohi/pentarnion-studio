% The first two branches share one repeated algebraic leading root.
syms x y g real;
record rational_refinement=sympoly("ramified_series",(y^2-2)^2-8*x^2,[x;y],
    options(auto_refine=1,generator=g,branch=1,terms=4));
assert(rational_refinement.outcome=="verified" && rational_refinement.branch_count==4);
assert(rational_refinement.field_degree==2 && rational_refinement.unresolved_count==0);
assert(symzero(rational_refinement.value(1)-g)=="proved");
assert(symzero(rational_refinement.value(3)+g/4)=="proved");
mathdisplay(rational_refinement.value);

% The next edge now has roots +/-g in the selected number field.
record algebraic_refinement=sympoly("ramified_series",(y^2-2)^2-16*x^2,[x;y],
    options(auto_refine=1,generator=g,branch=2,terms=4));
assert(algebraic_refinement.outcome=="verified" && algebraic_refinement.branch_count==4);
assert(symzero((algebraic_refinement.value(2)-g)*(algebraic_refinement.value(2)+g))=="proved");
assert(symzero(algebraic_refinement.value(3)+g/2)=="proved");
mathdisplay(algebraic_refinement.value);

% This next edge has roots +/-sqrt(3), outside Q(sqrt(2)).
record needs_extension=sympoly("ramified_series",(y^2-2)^2-24*x^2,[x;y],
    options(auto_refine=1,generator=g,branch=1,terms=4));
assert(needs_extension.outcome=="branch_unresolved" && needs_extension.unresolved_count==4);
