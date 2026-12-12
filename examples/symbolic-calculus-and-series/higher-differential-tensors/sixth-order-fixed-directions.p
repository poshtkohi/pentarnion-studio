syms x y real;
symbolic f=x^4*y^2;
symbolic_matrix sixth=symfrechet(f,[x;y],options(order=6));
assert(symzero(sixth(1,4)-48)=="proved");
assert(symzero(sixth(1,1))=="proved");

symbolic_matrix weighted_direction=[x;0];
symbolic_matrix ex=symexactmatrix("[1;0]");
symbolic_matrix ey=symexactmatrix("[0;1]");
symbolic fixed=symfrechet(f,[x;y],weighted_direction,ex,ex,ex,ey,ey);
assert(symzero(fixed-48*x)=="proved");
mathdisplay(fixed);
