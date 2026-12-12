% X2 is a correlated proxy for the binary response X1.
symbolic_matrix X=symexactmatrix("[0,0;0,1;1,0;1,1]");
symbolic_matrix masses=symexactmatrix("[3;1;1;3]");
symbolic_matrix response=symexactmatrix("[0;0;1;1]");
record proxy=symadvanced("shapley_finite",X,options(weights=masses,response=response));
assert(proxy.has_effects==1 && proxy.subsets_evaluated==4 && proxy.support_size==4);
symbolic_matrix effects=proxy.effects;
symbolic_matrix contributions=proxy.variance_contributions;
assert(symzero(effects(1,1)-rational("7/8"))=="proved");
assert(symzero(effects(2,1)-rational("1/8"))=="proved");
assert(symzero(contributions(1,1)+contributions(2,1)-proxy.response_variance)=="proved");
mathdisplay(effects);
mathdisplay(contributions);

% A response given by an exact table can contain arbitrary interactions.
symbolic_matrix equal_masses=symexactmatrix("[1;1;1;1]");
symbolic_matrix interaction=symexactmatrix("[0;0;0;1]");
record nonlinear=symadvanced("shapley_finite",X,options(weights=equal_masses,response=interaction));
symbolic_matrix interaction_effects=nonlinear.effects;
assert(symzero(interaction_effects(1,1)-rational("1/2"))=="proved");
assert(symzero(interaction_effects(2,1)-rational("1/2"))=="proved");
mathdisplay(nonlinear.response_variance);
