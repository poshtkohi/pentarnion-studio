% Two thickened quadratic equations share the same residue field.
syms x y t real;
symbolic_matrix coupled=[(x^2-t)^3;(y^2-t)^3];
record cover=sympoly("ideal_decompose",coupled,[x;y;t],
    options(generic_first=1,max_fibre_dimension=32,max_projections=1,max_trials=4));
assert(cover.complete==1 && cover.component_count==2);
assert(cover.generic_certificate=="square_free_elimination_and_saturation");
assert(cover.generic_dimension==36 && cover.generic_radical_dimension==4);
mathdisplay(cover.value);
mathdisplay(cover.radical_components);

% Mixed nilpotent monomials change the dimension without moving the support.
symbolic_matrix mixed=[(x^2-t)^4;y^13;(x^2-t)*y^2];
record thickening=sympoly("ideal_decompose",mixed,[x;y;t],
    options(generic_first=1,max_fibre_dimension=32,max_projections=1));
assert(thickening.complete==1 && thickening.component_count==1);
assert(thickening.generic_certificate=="square_free_elimination_and_saturation");
assert(thickening.generic_dimension==38 && thickening.generic_radical_dimension==2);
mathdisplay(thickening.radical_components);
