% q(1) integrates x over [0,1]. The nonlinear boundary uses x(0)*q(1).
syms x q t xl ql xr qright target real;
symbolic_model model=symode([0;x],[x;q],t);
symbolic_matrix start=symexactmatrix("[7/5;0]");
record branch=mpbvpsolve(model,start,[0;1/2;1],
    options(boundary=[ql;xl*qright-target],left_state=[xl;ql],right_state=[xr;qright],
            digits=85,tolerance="1e-44",atol="1e-55",
            continuation_parameter="target",continuation_values=[2;3]));
assert(branch.outcome=="converged" && branch.verified==1 && branch.continuation_completed==2);
assert(abs(evalf(vpa(branch.continuation_initial(1,1)-symexact("sqrt(2)"),80)))<1e-40);
assert(abs(evalf(vpa(branch.continuation_initial(2,1)-symexact("sqrt(3)"),80)))<1e-40);
assert(abs(evalf(vpa(branch.boundary_residual,80)))<1e-43);
mathdisplay(branch.continuation_initial);
