% A 3F2 series with coefficient 1/(n+1)^2, corresponding to Li_2(z)/z.
record h=symadvanced("hypergeometric_series",[1,1,1],[2,2],options(order=5));
assert(h.has_value==1);
assert(h.verification=="exact_residual_verified");
assert(h.convergence=="unit_disk");
assert(symzero(h.value(3,1)-symexact("1/9"))=="proved");
mathdisplay(h);

% A 2F0 recurrence gives factorial coefficients and zero convergence radius.
record formal=symadvanced("hypergeometric_series",[1,1],[],options(order=4));
assert(formal.convergence=="divergent_formal");
assert(symzero(formal.value(5,1)-24)=="proved");
mathdisplay(formal);

% The second resonance forces the earlier free seed to vanish.
record resonant=symadvanced("hypergeometric_series",0,[0,-2],options(order=5));
assert(resonant.outcome=="resonant_family");
assert(resonant.resonance_count==2);
assert(resonant.free_count==1);
assert(symzero(resonant.value(4,2)-1)=="proved");
mathdisplay(resonant);
