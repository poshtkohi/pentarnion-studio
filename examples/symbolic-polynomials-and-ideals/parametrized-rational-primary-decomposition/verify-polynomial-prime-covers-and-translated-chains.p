syms x y z t real;

% Two real polynomial maps of a curve with a 24-dimensional generic quotient.
symbolic_matrix generators=[x^4-(z+1)^5;y^6-(z+1)^7];
symbolic_matrix maps=[t^15,t^14,t^12-1;t^15,-t^14,t^12-1];
record cover=sympoly("ideal_decompose",generators,[x;y;z],
    options(parameter_maps=maps,map_parameters=t));
assert(cover.complete==1 && cover.component_count==2);
assert(cover.decomposition_method=="verified_polynomial_parametric_cover");
mathdisplay(cover.radical_components);

% One valid map alone does not recover the input ideal.
record incomplete=sympoly("ideal_decompose",generators,[x;y;z],
    options(parameter_maps=[t^15,t^14,t^12-1],map_parameters=t));
assert(incomplete.complete==0 && incomplete.outcome=="parametric_cover_not_equal");

% Keep the multiplicity along a translated, thickened coordinate line.
record translated=sympoly("regular_chains",[(x-1)^2;(x-1)*(y+2);(y+2)^2],[x;y;z]);
assert(translated.complete==1 && translated.chain_count==2 && translated.unresolved_count==0);
mathdisplay(translated.saturated_ideals);
