syms t x1 x2 x3 x4 z1 z2 z3 z4 r1 r2 r3 r4 real;

% The first RHS uses the current state, the clock, four delayed values
% and four delayed slopes. Its positivity terms vanish on the exact path.
symbolic F=1+((z1-t-3/4)^2+(z2-t-7/4)^2+(z3-t-11/4)^2+(z4-t-15/4)^2+(r1-1)^2+(r2-1)^2+(r3-1)^2+(r4-1)^2+(x1-1-t)^2)/512;
record bounds=sympoly("certify_neutral_delay",[F;1;1;1],[x1;x2;x3;x4],options(
    time=t,delayed=[z1;z2;z3;z4],delayed_derivatives=[r1;r2;r3;r4],
    history=[1+t;2+t;3+t;4+t],history_lower=rational("-1/4"),
    lag=rational("1/4"),upper=rational("1/2"),step=rational("1/32")));
assert(bounds.trajectory_complete==1 && bounds.dense_expression_count==1);
integer last=bounds.slab_count;
assert(evalf(bounds.value(last,3))<=1.5 && evalf(bounds.value(last,4))>=1.5);
assert(evalf(bounds.value(last,5))<=1 && evalf(bounds.value(last,6))>=1);
mathdisplay(bounds.value(last,4));
