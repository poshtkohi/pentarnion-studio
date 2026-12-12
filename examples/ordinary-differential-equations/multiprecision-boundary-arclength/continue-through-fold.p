% This nonlinear condition uses a genuine interior knot and an integral state.
syms x q t xl ql xm qm xr qright real;
symbolic_model integral_model=symode([0;x],[x;q],t);
symbolic_matrix seed=symexactmatrix("[7/5;0]");
record interior=mpbvpsolve(integral_model,seed,[0;1/2;1],
    options(boundary=[ql;xm*qm-1],node_symbols=[xl,ql;xm,qm;xr,qright],
            digits=85,tolerance="1e-44",atol="1e-55"));
assert(interior.verified==1);
assert(abs(evalf(vpa(interior.node_states(2,2)-symexact("sqrt(2)/2"),80)))<1e-40);

% A constant state p is free during correction, so the branch crosses x=0.
syms p pl pr real;
symbolic_matrix zero_rhs=symexactmatrix("[0;0]");
symbolic_model fold_model=symode(zero_rhs,[x;p],t);
symbolic_matrix before_fold=symexactmatrix("[1/4,1/16;1/4,1/16]");
symbolic_matrix near_fold=symexactmatrix("[1/8,1/64;1/8,1/64]");
symbolic_matrix initial=symexactmatrix("[1/8;1/64]");
record fold=mpbvpsolve(fold_model,initial,[0;1],
    options(boundary=xl^2-pl,node_symbols=[xl,pl;xr,pr],
            arclength_previous=before_fold,arclength_current=near_fold,
            arclength_coordinate=2,arclength_steps=3,arclength_step="1/5",
            digits=85,tolerance="1e-44",atol="1e-55"));
assert(fold.verified==1 && fold.arclength_completed==3);
assert(evalf(fold.arclength_initial(5,1)) < -0.2);
mathdisplay(fold.arclength_initial);
