% The generic quotient has basis x^a*y^b for 0 <= a < 2 and 0 <= b < 15.
% Sparse elimination verifies that the powers of x span this quotient.
syms x y z u v real;
symbolic_matrix generators=[x^2-y^3;(y^5-z-u*v)^2*(y^5-z-u*v-1)];
record cover=sympoly("ideal_decompose",generators,[x;y;z;u;v],
    options(generic_first=1,max_fibre_dimension=32,max_projections=1,max_trials=2));
assert(cover.complete==1 && cover.component_count==2);
assert(cover.generic_certificate=="cyclic_krylov_basis");
assert(cover.generic_dimension==30 && cover.generic_radical_dimension==20);
mathdisplay(cover.value);
mathdisplay(cover.radical_components);
