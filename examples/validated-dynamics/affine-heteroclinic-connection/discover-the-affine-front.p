syms x y s real;
symbolic p=-x^2*(1-x)^3;
symbolic_matrix begin_point=symexactmatrix("[0;1]");
symbolic_matrix end_point=symexactmatrix("[1;3]");
record front=sympoly("certify_affine_connection",[p;2*p],[x;y],
    options(start=begin_point,finish=end_point,parameter=s));
assert(front.outcome=="verified" && front.connection_type=="heteroclinic");
assert(front.direction==-1 && front.interior_equilibria==0);
assert(front.start_vanishing_order==2 && front.finish_vanishing_order==3);
assert(symzero(front.value(1,1)-1)=="proved" && symzero(front.value(1,2))=="proved");
assert(symzero(front.segment_speed+s^2*(1-s)^3)=="proved");
assert(symzero(front.segment_path(2)-1-2*s)=="proved");
mathdisplay(front.segment_path);
mathdisplay(front.segment_speed);

% An even-order zero still blocks the full connection.
symbolic stopped=x*(1-x)*(1-2*x)^2;
record split=sympoly("certify_affine_connection",[stopped;2*stopped],[x;y],
    options(start=begin_point,finish=end_point));
assert(split.outcome=="interior_equilibrium" && split.interior_equilibria==1);
