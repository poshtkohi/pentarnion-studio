% Independent uncertainty in characteristic length and speed.
symbolic_matrix D=symexactmatrix("[1,1,0;0,-1,1]");
record bounded_scales=symadvanced("dimension_scales",D,options(
    anchors=symexact([1;2]),anchor_lower=symexact([2;1]),anchor_upper=symexact([3;4])));
assert(bounded_scales.outcome=="certified_scale_bounds" && bounded_scales.anchor_mode=="interval_box");
assert(symtruth(sympredicate("eq",2*bounded_scales.value(3,1)-1))=="true");
assert(symtruth(sympredicate("eq",bounded_scales.value(3,2)-3))=="true");
assert(symtruth(sympredicate("eq",bounded_scales.reciprocal_scales(3,1)*3-1))=="true");
mathdisplay(bounded_scales.value);

% A characteristic area with uncertain value gives an irrational length interval.
symbolic_matrix area_dimensions=symexactmatrix("[2,1]");
record length_bounds=symadvanced("dimension_scales",area_dimensions,options(
    anchors=1,anchor_lower=2,anchor_upper=3,root_bits=40));
assert(length_bounds.root_bits==40 && length_bounds.outcome=="certified_scale_bounds");
assert(symtruth(sympredicate("lt",length_bounds.value(2,1)^2-2))=="true");
assert(symtruth(sympredicate("gt",length_bounds.value(2,2)^2-3))=="true");
mathdisplay(length_bounds.value);
