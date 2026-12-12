% Give the imaginary basis vector units of sqrt(metre).
algebra complex_table=builtin_algebra("complex");
symbolic_matrix dims=symexactmatrix("[0,0,0,0,0,0,0;1/2,0,0,0,0,0,0]");
record required=symstructure("basis_dimensions",complex_table,dims);
assert(required.structure_terms_checked==4 && required.non_dimensionless_terms==1);
assert(required.dimensionless_compatible==0);
% The coefficient of i*i=-1 must carry one metre with this convention.
assert(symzero(required.value(4,4)-1)=="proved");
mathdisplay(required.value);

% The nilpotent square in the dual algebra imposes no corresponding constraint.
algebra dual_table=builtin_algebra("dual");
record admitted=symstructure("basis_dimensions",dual_table,dims);
assert(admitted.structure_terms_checked==3 && admitted.dimensionless_compatible==1);
