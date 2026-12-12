syms x y u v ax ay q w aw time_symbol real;
record circle=sympoly("variational_jets",(u^2+v^2)/2,[x,u,ax;y,v,ay],
    options(constraints=x^2+y^2-1,generator=[-y;x]));
assert(circle.constraint_status=="regular_chart_verified" && circle.constraint_verified==1);
assert(symzero(circle.constraint_determinant-4*(x^2+y^2))=="proved");
assert(symzero(circle.constraint_acceleration_numerators(1,1)+4*x*(u^2+v^2))=="proved");
assert(circle.noether_constraint_tangency_verified==1);
assert(symzero(circle.noether_charge-(x*v-y*u))=="proved");
mathdisplay(circle.constraint_acceleration_numerators);
mathdisplay(circle.noether_charge);

% A moving guide can supply work. The rate also includes explicit L_t.
record moving=sympoly("variational_jets",w^4/4+time_symbol*q,[q,w,aw],
    options(time=time_symbol,constraints=q-time_symbol^2));
assert(moving.constraint_verified==1 && symzero(moving.constraint_determinant-1)=="proved");
assert(symzero(moving.constraint_acceleration_numerators(1,1)-2)=="proved");
assert(symzero(moving.constraint_time_power_numerator-2*time_symbol*(6*w^2-time_symbol))=="proved");
assert(symzero(moving.constraint_energy_balance_residual)=="proved");
mathdisplay(moving.constraint_time_power_numerator);

% Dependent constraints leave the multiplier block singular.
record dependent=sympoly("variational_jets",(u^2+v^2)/2,[x,u,ax;y,v,ay],options(constraints=[x;2*x]));
assert(dependent.constraint_status=="singular_kkt" && dependent.constraint_verified==0);
