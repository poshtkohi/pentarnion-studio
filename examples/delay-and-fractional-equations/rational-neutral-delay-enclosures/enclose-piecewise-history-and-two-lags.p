syms t x y v zx zy zv wx wy wv rx ry rv sx sy sv real;

% The two history columns meet at t=-1/4 with equal values and slopes.
symbolic_matrix H=[(1+t)*(1+t^2)+(t+1/4)^2,1+t;2-t,2-t;3+2*t,3+2*t];
symbolic_matrix HD=[1+t^2,1;1,1;1,1];
symbolic_matrix F=[1+(rx-1)^2/64;-1+(sy+1)^2/64;2+(rv-2)^2/64];
symbolic_matrix FD=[1;1;1+(zv-5/2-2*t)^2/64];
record bounds=sympoly("certify_neutral_delay",F,[x;y;v],options(
    time=t,delayed=[zx;zy;zv;wx;wy;wv],delayed_derivatives=[rx;ry;rv;sx;sy;sv],
    history=H,history_denominator=HD,history_knots=rational("-1/4"),
    lag=[rational("1/4");1/2+(x-1-t)^2/64],lag_denominator=[1;1+(y-2+t)^2/64],
    rhs_denominator=FD,history_lower=rational("-3/4"),
    upper=rational("3/4"),step=rational("1/32")));
assert(bounds.trajectory_complete==1 && bounds.history_piece_count==2);
assert(bounds.lag_count==2 && bounds.state_count==3 && bounds.proved_until=="3/4");

% Compare the final certified slab against the manufactured trajectory.
integer last=bounds.slab_count;
assert(evalf(bounds.value(last,3))<=1.75 && evalf(bounds.value(last,4))>=1.75);
assert(evalf(bounds.value(last,7))<=1.25 && evalf(bounds.value(last,8))>=1.25);
assert(evalf(bounds.value(last,11))<=4.5 && evalf(bounds.value(last,12))>=4.5);
mathdisplay(bounds.value(last,3));
