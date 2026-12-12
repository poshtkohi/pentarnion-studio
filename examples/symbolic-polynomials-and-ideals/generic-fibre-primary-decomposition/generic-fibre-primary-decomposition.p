% Neither equation gives a linear graph in the original coordinates.
syms x y z real;
record covers=sympoly("ideal_decompose",[x^2+y^2;y^2+z^2],[x;y;z]);
assert(covers.complete==1 && covers.component_count==2);
assert(covers.decomposition_method=="generic_fibre_primary_decomposition");
assert(covers.generic_dimension==4 && covers.generic_radical_dimension==4);
mathdisplay(covers.radical_components);

% At z=0 two exceptional components retain their doubled structure.
record exceptional=sympoly("ideal_decompose",[x^2-z^2-1;z^2*(y^2-z^2-2)],
    [x;y;z],options(generic_first=1,max_trials=8));
assert(exceptional.complete==1 && exceptional.component_count==3);
assert(exceptional.decomposition_method=="generic_fibre_primary_decomposition");
assert(exceptional.generic_dimension==4);
mathdisplay(exceptional.value);