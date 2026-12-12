syms x y z u v w real;

% A nonseparated two-velocity system is uniquely solvable off the origin.
record radial=sympoly("dae_decompose",[x*u+y*v-1;y*u-x*v;symexact(0)],[x;y],
    options(velocities=[u;v],nonzero=x^2+y^2));
assert(radial.complete==1 && radial.jet_graph_kind=="rational");
assert(radial.free_velocity_count==0);
mathdisplay(radial.value);

% The closed block includes the differentiated constraint w=2*x*u.
record constrained=sympoly("dae_decompose",[z-x^2;x*u+y*v-1;y*u-x*v;symexact(0)],[z;x;y],
    options(velocities=[w;u;v],nonzero=x^2+y^2));
assert(constrained.complete==1 && constrained.jet_graph_kind=="rational");
assert(constrained.prolongation_rounds>=1);
mathdisplay(constrained.value);

% Without a valid nonzero domain the degenerate origin must be retained.
record unknown=sympoly("dae_decompose",[x*u+y*v;y*u-x*v;symexact(0)],[x;y],
    options(velocities=[u;v]));
assert(unknown.complete==0);
