syms s t real;
algebra SquareZero=import_algebra("square-zero-radical-table.json");

% Every line in this chart is contained in the two-dimensional square-zero radical.
symbolic_matrix radical_chart=[0;1;t];
record family=symstructure("subspace_closure",SquareZero,
    options(chart=radical_chart,pivots=2,kind="two_sided_ideal"));
assert(family.closure_status=="all_chart_parameters");
assert(symzero(family.value(1,1))=="proved");
display(family.text);
mathdisplay(family.value);

% A line with chart vector (1,s,t) is a subalgebra exactly when both residuals vanish.
symbolic_matrix graph_chart=[1;s;t];
record graph_family=symstructure("subspace_closure",SquareZero,
    options(chart=graph_chart,pivots=1,kind="subalgebra"));
assert(graph_family.closure_status=="conditions_required");
assert(symzero(graph_family.value(1,1)-s)=="proved");
assert(symzero(graph_family.value(2,1)-t)=="proved");
mathdisplay(graph_family.value);
