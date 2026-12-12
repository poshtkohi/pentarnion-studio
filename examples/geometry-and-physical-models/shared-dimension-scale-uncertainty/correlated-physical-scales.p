% Shared uncertainty u changes the length scale as u and time scale as u^2.
symbolic_matrix dimensions=symexactmatrix("[1,0,1;0,1,-1]");
record correlated=symadvanced("dimension_scales",dimensions,options(
    anchors=symexactmatrix("[1,2]"),anchor_lower=symexact("2"),anchor_upper=symexact("3"),
    anchor_dependence=symexactmatrix("[1;2]")));
assert(correlated.outcome=="certified_scale_bounds");
assert(correlated.anchor_mode=="shared_monomial_box");
assert(symzero(correlated.value(3,1)-symexact("1/3"))=="proved");
assert(symzero(correlated.value(3,2)-symexact("1/2"))=="proved");
% A ratio of perfectly shared scales has no uncertainty.
record cancelled=symadvanced("dimension_scales",dimensions,options(
    anchors=symexactmatrix("[1,2]"),anchor_lower=symexact("2"),anchor_upper=symexact("3"),
    anchor_dependence=symexactmatrix("[1;1]")));
assert(symzero(cancelled.value(3,1)-1)=="proved");
assert(symzero(cancelled.value(3,2)-1)=="proved");
mathdisplay(correlated.value);
mathdisplay(correlated.latent_exponents);
mathdisplay(cancelled.value);
