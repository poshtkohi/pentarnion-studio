syms x z u w t real;

% The constraints on x and x' force z and its first derivative.
record chain=sympoly("dae_decompose",[u-z;(1+t^2)*x-t],[x;z],
    options(velocities=[u;w],time=t));
assert(chain.complete==1 && chain.jet_graph_kind=="rational");
assert(chain.prolongation_rounds>=2);
mathdisplay(chain.value);

% The constraint x=t*z forces t*w+z=1. The factor t needs a proof.
record open_chart=sympoly("dae_decompose",[u-1;t*z-x;symexact(0)],[x;z],
    options(velocities=[u;w],time=t,nonzero=t));
assert(open_chart.complete==1 && open_chart.jet_graph_kind=="rational");
assert(symzero(open_chart.jet_guard-t)=="proved");
mathdisplay(open_chart.value);

record unresolved=sympoly("dae_decompose",[u-1;t*z-x;symexact(0)],[x;z],
    options(velocities=[u;w],time=t));
assert(unresolved.complete==0);
