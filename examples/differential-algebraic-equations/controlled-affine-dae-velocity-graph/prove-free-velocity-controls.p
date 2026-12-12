syms x y z u v w real;

% This coupled rank-two block leaves z' free on the stated domain.
record controlled=sympoly("dae_decompose",[x*u+y*v-z*w-1;y*u-x*v],[x;y;z],
    options(velocities=[u;v;w],nonzero=x^2+y^2));
assert(controlled.complete==1 && controlled.jet_graph_kind=="rational");
assert(controlled.free_velocity_count==1);
mathdisplay(controlled.value);

% Differentiating z=x^2 gives w=2*x*u. The guard x!=0 permits solving for v
% even if y is zero, so u remains a free control.
record constrained=sympoly("dae_decompose",[z-x^2;y*u-x*v-1],[z;x;y],
    options(velocities=[w;u;v],nonzero=x));
assert(constrained.complete==1 && constrained.free_velocity_count==1);
assert(constrained.prolongation_rounds>=1);
mathdisplay(constrained.value);

% Requiring w^2=1 cannot be absorbed into a free smooth control.
record unresolved=sympoly("dae_decompose",[x*u+y*v-z*w-1;y*u-x*v;w^2-1;symexact(0)],[x;y;z],
    options(velocities=[u;v;w],nonzero=x^2+y^2));
assert(unresolved.complete==0);
