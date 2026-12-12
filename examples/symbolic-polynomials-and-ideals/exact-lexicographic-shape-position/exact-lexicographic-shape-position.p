% The repeated real point contributes two dimensions to the quotient algebra.
syms u v t real;
record points=sympoly("shape_position",[u-v-1;v-t^2;(t-2)^2*(t^2+1)],[u;v;t]);
assert(points.outcome=="shape_position" && points.dimension_status=="zero_dimensional");
assert(points.parameter_coordinate=="t" && points.quotient_dimension==4);
assert(points.has_point_counts==1 && points.is_radical==0);
assert(points.distinct_real_points==1 && points.distinct_nonreal_points==2);
assert(points.distinct_complex_points==3);
assert(symzero(points.coordinate_polynomials(1)-(t^2+1))=="proved");
assert(symzero(points.coordinate_polynomials(2)-t^2)=="proved");
assert(symzero(points.parameter_polynomial-(t-2)^2*(t^2+1))=="proved");
assert(symzero(points.squarefree_polynomial-(t-2)*(t^2+1))=="proved");
mathdisplay(points.value);
mathdisplay(points.squarefree_polynomial);

% Two choices of u over each t prevent shape position for the chosen coordinate.
record nonseparating=sympoly("shape_position",[u^2-1;t^2-1],[u;t]);
assert(nonseparating.outcome=="zero_dimensional_outside_shape");
assert(nonseparating.quotient_dimension==4 && nonseparating.has_point_counts==0);
display(nonseparating.text);
