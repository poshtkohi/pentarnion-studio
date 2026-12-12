% Hidden constraints require x=v=y=w=0. The remaining rate c is free.
syms x v y w z c real;
symbolic_matrix equations=[x;v-y];
record family=sympoly("differential_characteristic_decompose",equations,[x,v;y,w;z,c]);
assert(family.complete==1 && family.hidden_constraint_rounds>=1);
assert(family.free_rate_component_count==1);
display(family.components);

% Verify a local analytic trajectory through an admissible anchored jet.
record lifted=sympoly("dae_analytic_lift",equations,[x,v;y,w;z,c],
    options(initial_jet=symexactmatrix("[0,0;0,0;2,3]")));
assert(lifted.outcome=="verified");
assert(symzero(lifted.initial_jet(3,2)-3)=="proved");
mathdisplay(lifted.value);

% These starting values satisfy the input polynomials but violate dx/dt=0.
record impossible=sympoly("dae_analytic_lift",equations,[x,v;y,w;z,c],
    options(initial_jet=symexactmatrix("[0,1;1,0;2,3]")));
assert(impossible.outcome=="initial_jet_mismatch");

% The nonzero pivot is impossible here. Its zero-pivot complement has c free.
record singular=sympoly("differential_characteristic_decompose",[x^2-y^2;v-y;w],
    [x,v;y,w;z,c]);
assert(singular.complete==1 && singular.hidden_constraint_rounds>=1);
assert(singular.free_rate_component_count==1);
