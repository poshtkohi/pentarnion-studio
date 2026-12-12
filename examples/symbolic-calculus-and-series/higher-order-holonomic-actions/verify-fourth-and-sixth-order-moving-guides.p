% A second-order action and the moving holonomic guide q=t^4.
syms q v a jerk snap fifth sixthjet t real;
record fourth=sympoly("variational_jets",(a^2+v^2)/2+t*q,[q,v,a,jerk,snap],
    options(time=t,constraints=q-t^4,constraint_anchor=symexact([1;4;12;24;1])));
assert(fourth.constraint_highest_order==4 && fourth.constraint_anchor_verified==1);
assert(symzero(fourth.constraint_anchor_highest_jets(1,1)-24)=="proved");
assert(symzero(fourth.constraint_anchor_multipliers(1,1)+13)=="proved");
mathdisplay(fourth.constraint_prolongations);

% A third-order action retains jets through order six.
record sixth=sympoly("variational_jets",jerk^2/2+t*q,[q,v,a,jerk,snap,fifth,sixthjet],
    options(time=t,constraints=q-t^6,constraint_anchor=symexact([1;6;30;120;360;720;1])));
assert(sixth.derivative_order==3 && sixth.constraint_anchor_verified==1);
assert(symzero(sixth.constraint_anchor_highest_jets(1,1)-720)=="proved");
assert(symzero(sixth.constraint_anchor_multipliers(1,1)-719)=="proved");
mathdisplay(sixth.constraint_prolongations);

% A faulty third initial derivative violates the guide's contact conditions.
record incompatible=sympoly("variational_jets",(a^2+v^2)/2+t*q,[q,v,a,jerk,snap],
    options(time=t,constraints=q-t^4,constraint_anchor=symexact([1;4;12;23;1])));
assert(incompatible.constraint_anchor_status=="lower_constraints_inconsistent");
mathdisplay(incompatible.constraint_anchor_residuals);
