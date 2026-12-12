syms x y real;

% Three rational points over GF(2), which one field-valued coordinate cannot separate.
record points=sympoly("modular_primary_decompose",[x^2-x;y^2-y;x*y],[x;y],options(prime=2));
assert(points.complete==1 && points.component_count==3);
assert(points.quotient_dimension==3 && points.radical_dimension==3);
mathdisplay(points.projectors);

% Two isomorphic residue fields of degree two, each with nilpotent length two.
record layered=sympoly("modular_primary_decompose",[(x^2+x+1)^2;y^2-y],[x;y],options(prime=2));
assert(layered.complete==1 && layered.component_count==2);
assert(layered.quotient_dimension==8 && layered.radical_dimension==4);
assert(symzero(layered.component_lengths(1)-2)=="proved");
assert(symzero(layered.component_lengths(2)-2)=="proved");
mathdisplay(layered.value);
mathdisplay(layered.radical_components);

% The hyperbola gives one certified prime component of dimension one.
record unbounded=sympoly("modular_primary_decompose",x*y+1,[x;y],options(prime=2));
assert(unbounded.complete==1 && unbounded.outcome=="primary_decomposition_certified");
assert(unbounded.component_count==1 && unbounded.krull_dimension==1);
assert(symzero(unbounded.radical_components(1,2)-(x*y+1))=="proved");
