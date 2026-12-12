syms u v real;
symbolic_matrix D=symexactmatrix("[1,0,1,1/2;0,1,-1,0]");
symbolic_matrix maps=[(1+u^2)/(2+v^2);(2+2*u^2)/(2+v^2)];
record scales=sympoly("certify_rational_dimension_scales",D,[u;v],
    options(anchors=[1;2],anchor_maps=maps,lower=[-1;-1],upper=[1;1],box_depth=4));
assert(scales.outcome=="certified_scale_bounds" && scales.boxes_checked==16);
assert(symzero(scales.value(3,1)-symexact("1/2"))=="proved");
assert(symzero(scales.value(3,2)-symexact("1/2"))=="proved");
assert(symzero(scales.reciprocal_scales(3,1)-2)=="proved");
mathdisplay(scales.value);
display(scales.scale_certificate);
