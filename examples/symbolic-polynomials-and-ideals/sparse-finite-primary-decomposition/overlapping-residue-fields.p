% Split a 64-dimensional quotient with two copies of the same quadratic residue field.
syms x y real;
record result=sympoly("ideal_decompose",[(x^2-2)^4;(y^2-2)^4],[x;y]);
assert(result.complete==1 && result.component_count==2);
assert(result.decomposition_method=="sparse_radical_projector_lift");
assert(result.quotient_dimension==64 && result.radical_dimension==4);
assert(symzero(result.component_dimensions(1)-32)=="proved");
assert(symzero(result.component_lengths(1)-16)=="proved");
mathdisplay(result.radical_components);
mathdisplay(result.component_lengths);
