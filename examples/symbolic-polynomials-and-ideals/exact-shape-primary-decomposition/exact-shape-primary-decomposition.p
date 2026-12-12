% Lift the parameter powers and idempotents to the original shape ideal.
syms x t real;
symbolic_matrix systems=[x-t^2;(t-1)^2*(t+2)*(t^2+1)^3];
record parts=sympoly("shape_primary_decomposition",systems,[x;t]);
assert(parts.outcome=="primary_decomposition_certified" && parts.has_components==1);
assert(parts.component_count==3 && parts.nilpotent_component_count==2);
assert(parts.quotient_dimension==9);
assert(symzero(parts.coordinate_relations(1)-(x-t^2))=="proved");
symbolic sum_projectors=parts.parameter_components(1,3)+parts.parameter_components(2,3)+parts.parameter_components(3,3)-1;
record projection_check=sympoly("reduce",sum_projectors,[x;t],options(rhs=systems));
assert(symzero(projection_check.value)=="proved");
record orthogonality=sympoly("reduce",parts.parameter_components(1,3)*parts.parameter_components(2,3),[x;t],options(rhs=systems));
assert(symzero(orthogonality.value)=="proved");
mathdisplay(parts.value);
mathdisplay(parts.radical_components);
