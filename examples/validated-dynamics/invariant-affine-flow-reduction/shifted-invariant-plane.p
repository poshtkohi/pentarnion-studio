% A shifted, nonorthogonal plane: (x,y,z) = (1+u+v,2*u,3+v).
syms x y z u v a real;
symbolic_matrix B=symexactmatrix("[1,1;2,0;0,1]");
symbolic_matrix b=symexactmatrix("[1;0;3]");
symbolic_matrix C=symexactmatrix("[0,1/2,0;0,0,1]");
symbolic normal=x+2-y/2-z;
symbolic_matrix F=[-a*y/2+(z-3)^2+normal^2;-a*y;(z-3)^2];
record plane=sympoly("restrict_affine_flow",F,[x;y;z],
    options(coordinates=[u;v],parameters=a,embedding=B,offset=b,projection=C));
assert(plane.outcome=="invariant_affine_reduction" && plane.inverse_verified==1);
assert(plane.chart_rank==2 && plane.ambient_dimension==3 && plane.invariance_verified==1);
assert(symzero(plane.value(1)+a*u)=="proved" && symzero(plane.value(2)-v^2)=="proved");
assert(symzero(plane.coordinate_map(1)-y/2)=="proved" && symzero(plane.coordinate_map(2)-z+3)=="proved");
assert(symzero(plane.embedding_map(1)-1-u-v)=="proved");
mathdisplay(plane.value);
mathdisplay(plane.embedding_map);

% A canceled parameter division still restricts the certified domain.
record guarded=sympoly("restrict_affine_flow",F+[0;0;a/a-1],[x;y;z],
    options(coordinates=[u;v],parameters=a,embedding=B,offset=b,projection=C));
assert(guarded.invariance_verified==1 && guarded.parameter_conditions!="[]");

% Adding a normal component makes this same plane fail the tangency test.
record failed=sympoly("restrict_affine_flow",F+[1;0;0],[x;y;z],
    options(coordinates=[u;v],parameters=a,embedding=B,offset=b,projection=C));
assert(failed.outcome=="chart_not_invariant" && failed.has_value==0);
assert(failed.inverse_verified==1 && failed.invariance_verified==0);
assert(symzero(failed.invariance_residual(1)-1)=="proved");
mathdisplay(failed.invariance_residual);
