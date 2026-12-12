syms x y t real;

% A finite degree-35 field from coprime irreducible degrees five and seven.
record finite_case=sympoly("ideal_decompose",[x^5-2;y^7-3],[x;y]);
assert(finite_case.complete==1 && finite_case.component_count==1);
assert(finite_case.decomposition_method=="separated_monic_coprime_fields");
display("Prime generators of the finite quotient");
mathdisplay(finite_case.radical_components);

% The square in the first relation contributes a genuinely primary power.
record parametric_case=sympoly("ideal_decompose",[(x^2+t*x+t)^2*(x^3+t*x+t);y^5+t*y+t],[x;y;t]);
assert(parametric_case.complete==1 && parametric_case.component_count==2);
assert(parametric_case.decomposition_method=="separated_monic_coprime_fields");
display("Parametric primary components and their radicals");
mathdisplay(parametric_case.value);
mathdisplay(parametric_case.radical_components);
