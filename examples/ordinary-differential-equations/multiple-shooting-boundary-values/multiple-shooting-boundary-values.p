% Recover the analytic trajectory for a nonautonomous equation.
ode parabola(t, real y) {
    y'=2*t;
}
record exact=bvpsolve(parabola,1,options(knots=[0,.5,2],
    left=2,right=1,target=4,method="adams"));
assert(exact.converged==1 && exact.verified==1);
assert(norm(exact.states-exact.t.^2)<1e-7);
assert(exact.t(1)==0 && exact.t(end)==2);
record interior=bvpsolve(parabola,1,options(knots=[0,.5,2],
    node_constraints=[0,1,0],target=.25,method="adams"));
assert(interior.converged==1 && norm(interior.states-interior.t.^2)<1e-7);

% Solve the same nonlinear Bratu boundary problem from two branch seeds.
ode bratu(t, real y, real v) {
    y'=v;
    v'=-exp(y);
}
matrix left_bc=[1,0;0,0];
matrix right_bc=[0,0;1,0];
matrix knots=[0,.25,.5,.75,1];
% Integrate the Bratu shots more tightly than the 1e-7 boundary and continuity checks.
record low=bvpsolve(bratu,[0,0],options(knots=knots,left=left_bc,right=right_bc,target=[0;0],
    rtol=1e-11,atol=1e-13));
matrix high_guess=[0,10.91;2.63,9.68;4.12,0;2.63,-9.68;0,-10.91];
record high=bvpsolve(bratu,[0,0],options(knots=knots,left=left_bc,right=right_bc,target=[0;0],
    node_guess=high_guess,rtol=1e-11,atol=1e-13));
assert(low.converged==1 && high.converged==1);
assert(low.states(17,1)>0 && low.states(17,1)<1);
assert(high.states(17,1)>3.5 && high.states(17,1)<4.5);
assert(low.boundary_residual<1e-7 && high.boundary_residual<1e-7);
assert(high.continuity_residual<1e-7 && high.t(17)==.5);

% A zero boundary operator is rank deficient even at zero residual.
record missing=bvpsolve(parabola,0,options(knots=[0,1],left=0,right=0,target=0));
assert(missing.converged==0 && missing.status=="rank_deficient");
display("Bratu midpoint values: ",low.states(17,1)," ",high.states(17,1));

ode square_root_shooting(t,real y) {
    y'=sqrt(y);
}
record positive_branch=bvpsolve(square_root_shooting,100,
    options(knots=[0,1],left=0,right=1,target=1,node_guess=[100;1],method="bdf",
        rtol=1e-10,atol=1e-12));
assert(positive_branch.converged==1 && abs(positive_branch.states(1,1)-0.25)<2e-7);
assert(positive_branch.history(1,3)>0 && positive_branch.history(1,3)<1);
