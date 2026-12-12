% The x projection separates both quadratic residue fields.
% The primary components retain y^5; one also retains a squared relation in x.
syms x y z u v real;
symbolic_matrix generators=[(x^2-z-u*v)^2*(x^2-z-u*v-1);y^5];
record cover=sympoly("ideal_decompose",generators,[x;y;z;u;v],
    options(generic_first=1,max_fibre_dimension=32,max_projections=1,max_trials=1));
assert(cover.complete==1 && cover.component_count==2);
assert(cover.generic_certificate=="sparse_coordinate_radical");
assert(cover.generic_dimension==30 && cover.generic_radical_dimension==4);
mathdisplay(cover.value);
mathdisplay(cover.radical_components);
