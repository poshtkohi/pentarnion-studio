% The cubic rates are specified implicitly and admit an exact anchor.
syms x v y w real;
symbolic_matrix eq=[v^3+v-x^2-y^2-1;w^3+w-x-v+2];
record branch=sympoly("dae_analytic_lift",eq,[x,v;y,w],
    options(initial_jet=symexactmatrix("[1,1;0,0]")));
assert(branch.outcome=="verified" && branch.algebraic_coordinates==2);
assert(branch.chart_method=="automatic_implicit_rate_chart");
assert(symzero(branch.determinant_at_anchor-4)=="proved");
mathdisplay(branch.value);

% One algebraic rate constraint leaves the derivative of w free.
record family=sympoly("dae_analytic_lift",v^3+v+w^3+w-x^2-y^2-1,[x,v;y,w],
    options(initial_jet=symexactmatrix("[1,1;0,0]")));
assert(family.outcome=="verified" && family.free_chart_rate_count==1);
assert(family.chart_method=="automatic_free_implicit_rate_chart");
mathdisplay(family.value);
