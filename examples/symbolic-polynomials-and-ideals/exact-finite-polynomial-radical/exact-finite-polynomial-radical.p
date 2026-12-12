% A crossed grid has no separating coordinate among x and y.
syms x y real;
record grid=sympoly("zero_dimensional_radical",[(x^2-1)^2;y*(y^2+1)],[x;y],options(sign=x-1));
assert(grid.outcome=="radical_certified" && grid.has_point_counts==1);
assert(grid.quotient_dimension==12 && grid.radical_dimension==6 && grid.is_radical==0);
assert(grid.distinct_real_points==2 && grid.distinct_nonreal_points==4 && grid.distinct_complex_points==6);
assert(grid.has_sign_counts==1 && grid.negative_points==1 && grid.zero_points==1 && grid.positive_points==0);
assert(symzero(grid.trace_form(1,1)-12)=="proved");
record reduce_x=sympoly("reduce",x^2-1,[x;y],options(rhs=grid.value));
assert(symzero(reduce_x.value)=="proved");
mathdisplay(grid.value);

% The sign-weighted trace can have zero diagonal and nonzero off-diagonal entries.
record simple=sympoly("zero_dimensional_radical",[x^2-1;y^2-1],[x;y],options(sign=x));
assert(simple.is_radical==1 && simple.distinct_real_points==4);
assert(simple.negative_points==2 && simple.positive_points==2 && simple.zero_points==0);
