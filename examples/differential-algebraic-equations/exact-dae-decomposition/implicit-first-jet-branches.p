syms x z u w t real;

% x'=x on either of the constant algebraic sheets z=+1 or z=-1.
record regular=sympoly("dae_decompose",[u-x;z^2-1],[x;z],options(velocities=[u;w]));
assert(regular.complete==1 && regular.component_count==2);
assert(symzero(regular.velocity_jacobian_determinant-2*z)=="proved");
mathdisplay(regular.value);

% z=-1 lies outside the declared nonzero domain.
record selected=sympoly("dae_decompose",[u-x;z^2-1],[x;z],options(velocities=[u;w],nonzero=z+1));
assert(selected.complete==1 && selected.component_count==1);

% An explicit clock and a nonlinear velocity residual.
% At the singular jet u=t=0, differentiating u^2=t forces 0=1.
record clocked=sympoly("dae_decompose",u^2-t,x,options(velocities=u,time=t));
assert(clocked.complete==1 && clocked.singular_status=="excluded");
assert(clocked.singular_acceleration_checked==1);
mathdisplay(clocked.acceleration_numerators);

% u^2=x has a verified polynomial continuation through x=u=0.
record singular=sympoly("dae_decompose",u^2-x,x,options(velocities=u));
assert(singular.complete==1 && singular.regular_complete==1 && singular.component_count==2);
assert(singular.singular_status=="resolved_by_stratification");
display(singular.singular_status);
