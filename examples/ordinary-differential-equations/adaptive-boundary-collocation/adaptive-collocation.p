% Hermite–Simpson reproduces this time-dependent analytic trajectory.
ode parabola(t, real y) {
    y'=2*t;
}
record exact = bvpsolve(parabola,1,options(method="collocation",knots=[0,.5,2],
    left=2,right=1,target=4,tolerance=1e-10,defect_tolerance=1e-10));
assert(exact.converged==1 && exact.verified==1 && exact.defect_checked==1);
assert(exact.refinements==0 && exact.rhs_evaluations>0);
assert(norm(exact.states-exact.t.^2)<1e-9);
assert(exact.t(1)==0 && exact.t(end)==2);

% Refinement must preserve the original multipoint condition at t=1/2.
ode exponential_rate(t, real y) {
    y'=exp(t);
}
record adaptive = bvpsolve(exponential_rate,1,options(method="collocation",knots=[0,.5,1],
    node_constraints=[0,1,0],target=exp(.5),tolerance=1e-10,defect_tolerance=1e-4));
assert(adaptive.converged==1 && adaptive.refinements>0 && adaptive.defect_residual<=1e-4);
assert(adaptive.boundary_residual<1e-10 && adaptive.collocation_residual<1e-10);
assert(adaptive.mesh_history(end,1)>3 && adaptive.mesh_history(end,4)<adaptive.mesh_history(1,4));
assert(abs(adaptive.states(1)-1)<1e-5 && abs(adaptive.states(end)-exp(1))<1e-5);

% The nonlinear Bratu problem has two solutions reached from different guesses.
ode bratu(t, real y, real v) {
    y'=v;
    v'=-exp(y);
}
matrix left_bc=[1,0;0,0];
matrix right_bc=[0,0;1,0];
matrix base_mesh=[0,.25,.5,.75,1];
matrix high_guess=[0,10.91;2.63,9.68;4.12,0;2.63,-9.68;0,-10.91];
record low = bvpsolve(bratu,[0,0],options(method="collocation",knots=base_mesh,
    left=left_bc,right=right_bc,target=[0;0],defect_tolerance=.05));
record high = bvpsolve(bratu,[0,0],options(method="collocation",knots=base_mesh,
    left=left_bc,right=right_bc,target=[0;0],node_guess=high_guess,defect_tolerance=.05));
assert(low.converged==1 && high.converged==1 && high.refinements>0);
matrix low_peak_value=max(low.states(:,1));
matrix high_peak_value=max(high.states(:,1));
real low_peak=low_peak_value(1);
real high_peak=high_peak_value(1);
assert(low_peak>0 && low_peak<1);
assert(high_peak>3.5 && high_peak<4.5);
assert(high.boundary_residual<1e-7 && high.defect_residual<=.05);

% A discrete pass alone is insufficient if the off-site defect fails.
record limited = bvpsolve(exponential_rate,1,options(method="collocation",knots=[0,1],
    left=1,right=0,target=1,max_knots=2,defect_tolerance=1e-10));
assert(limited.status=="mesh_limit" && limited.converged==0 && limited.defect_checked==1);
assert(limited.collocation_residual<1e-7 && limited.defect_residual>1e-10);
record rounds = bvpsolve(exponential_rate,1,options(method="collocation",knots=[0,1],
    left=1,right=0,target=1,max_refinements=0,defect_tolerance=1e-10));
assert(rounds.status=="refinement_limit" && rounds.converged==0);
record missing = bvpsolve(parabola,0,options(method="collocation",knots=[0,1],left=0,right=0,target=0));
assert(missing.status=="rank_deficient" && missing.converged==0 && missing.verified==0);

display("Adaptive mesh history: ",adaptive.mesh_history);
display("Bratu peak values: ",low_peak," ",high_peak);
