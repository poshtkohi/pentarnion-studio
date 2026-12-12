syms x y u v p q real;

% Angular frequencies 1 and 2 are commensurate; sqrt(2) is separate.
record families=sympoly("classify_affine_linear_orbits",[-y;x-1;-2*v;2*u;-2*q;p],[x;y;u;v;p;q]);
assert(families.coverage_complete==1 && families.equilibrium_exists==1);
assert(families.frequency_count==3 && families.resonance_class_count==2);
assert(families.periodic_support_count==4 && families.orbit_excluded==0);
mathdisplay(families.equilibrium);
mathdisplay(families.value);

% Adding a constant drift prevents every periodic trajectory.
record drift=sympoly("classify_affine_linear_orbits",[-y;x;1],[x;y;p]);
assert(drift.equilibrium_exists==0 && drift.orbit_excluded==1);
display(drift.outcome);

% Generalized Jordan modes do not contribute to periodic motion.
record defective=sympoly("classify_affine_linear_orbits",[-y+u;x+v;-v;u],[x;y;u;v]);
assert(defective.frequency_count==1 && symzero(defective.value(1,4)-2)=="proved");
mathdisplay(defective.value);
