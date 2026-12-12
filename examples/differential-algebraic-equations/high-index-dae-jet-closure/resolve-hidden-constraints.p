syms x y z u v w t a real;

% The constraint on x forces two hidden state constraints and all three derivatives.
record chain=sympoly("dae_decompose",[u-y;v-z-t^2;x-t^4],[x;y;z],
    options(velocities=[u;v;w],time=t));
assert(chain.complete==1 && chain.jet_graph_verified==1);
assert(chain.prolongation_rounds==3 && chain.free_velocity_count==0);
mathdisplay(chain.value);

% A nonlinear hidden constraint is resolved as a smooth polynomial graph.
record nonlinear=sympoly("dae_decompose",[u-y-x^2;x-t^2],[x;y],
    options(velocities=[u;v],time=t));
assert(nonlinear.complete==1 && nonlinear.singular_status=="resolved_by_jet_closure");
mathdisplay(nonlinear.value);

% A single residual for two states leaves z' free.
record controlled=sympoly("dae_decompose",u-z^2,[x;z],options(velocities=[u;v]));
assert(controlled.jet_graph_verified==1 && controlled.free_velocity_count==1);
mathdisplay(controlled.value);

% Equality at a single clock value is insufficient. Advancing time fixes a=1.
record parameterized=sympoly("dae_decompose",[u-z;x-a*t^2;z-2*t],[x;z],
    options(velocities=[u;v],time=t,parameters=a));
assert(parameterized.complete==1 && parameterized.component_count==1);
mathdisplay(parameterized.value);
