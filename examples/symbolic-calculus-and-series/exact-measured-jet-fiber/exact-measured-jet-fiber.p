% Finite measured jets can leave global sign ambiguity even at full local rank.
syms x a real;
record ambiguous=sympoly("differential_jet_fiber",[a*x;x^2],x,options(parameters=a,measured=symexactmatrix("[1,1]")));
assert(ambiguous.outcome=="multiple_real_finite_jet" && ambiguous.has_point_counts==1);
assert(ambiguous.distinct_real_points==2 && ambiguous.distinct_complex_points==2);
assert(symzero(ambiguous.jet_formulas(1,2)-2*a*x^2)=="proved");
record fixed_a=sympoly("reduce",a-1/2,[x;a],options(rhs=ambiguous.value));
assert(symzero(fixed_a.value)=="proved");
mathdisplay(ambiguous.value);

% A source pole is incompatible, but an exact nearby rational point is valid.
record excluded=sympoly("differential_jet_fiber",[1/x;x],x,options(measured=0));
assert(excluded.outcome=="no_real_compatible_point" && excluded.distinct_complex_points==0);
assert(symzero(excluded.localization_guard-x)=="proved");
symbolic_matrix measurements=symexactmatrix("[1e-30,1e30]");
record near_pole=sympoly("differential_jet_fiber",[1/x;x],x,options(measured=measurements));
assert(near_pole.outcome=="unique_real_finite_jet" && near_pole.distinct_real_points==1);
assert(symzero(near_pole.value(1)-(x-symexact("1e-30")))=="proved");
mathdisplay(near_pole.value);
