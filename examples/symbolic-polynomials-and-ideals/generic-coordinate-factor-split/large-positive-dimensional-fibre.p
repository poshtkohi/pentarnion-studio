% A one-parameter family with a 45-dimensional generic quotient.
syms x y t real;
symbolic h=t^2+1;
symbolic_matrix equations=[x^3-h;
    (y^3-h)*(y^3-2*h)*(y^3-3*h)*(y^3-4*h)*(y^3-5*h)];
record split=sympoly("ideal_decompose",equations,[x;y;t],
    options(generic_first=1,max_fibre_dimension=16,max_projections=1));
assert(split.complete==1 && split.component_count==6);
assert(split.generic_dimension==45);
assert(split.generic_certificate=="coordinate_elimination_factor_split");
mathdisplay(split.radical_components);
