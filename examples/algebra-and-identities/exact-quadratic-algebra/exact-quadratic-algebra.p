% Exact import and independent symbolic comparison.
use_algebra("A_gamma",gamma=1);
algebra Aster=import_algebra("aster-quadratic-table.json");
algebra Sheared=import_algebra("aster-sheared-quadratic-table.json");

% EXACT-BEGIN
record comparison=algebra_check_gamma1(Aster);
display("Exact ordered basis pairs matching the independent canonical law",
    comparison.matches,"of 25");
display("Changed basis pairs",comparison.mismatches);
element<Aster> product_ij=symexact(Aster.i*Aster.j);
element<Aster> left_grouping=symexact((Aster.i*Aster.j)*Aster.j);
element<Aster> right_grouping=symexact(Aster.i*(Aster.j*Aster.j));
element<Aster> bracket_defect=left_grouping-right_grouping;
display("Exact i*j",symtext(product_ij));
display("Exact (i*j)*j",symtext(left_grouping));
display("Exact i*(j*j)",symtext(right_grouping));
display("Exact associator",symtext(bracket_defect));
display("Exact associator zero check",symzero(bracket_defect));
% EXACT-END

% Binary64 comparison through the regular native RHS, Jacobian and ODE APIs.
native function pentarnion old_rhs(pentarnion p,real rate) {
    pentarnion forcing=0.125+0.0625*i-0.09375*j+0.03125*k-0.046875*ell;
    return forcing+rate*(i*p)+0.125*((j*p)*p)-0.0625*(p*(k*p));
}
native function element<Aster> new_rhs(element<Aster> p,real rate) {
    element<Aster> forcing=0.125+0.0625*Aster.i-0.09375*Aster.j+0.03125*Aster.k-0.046875*Aster.ell;
    return forcing+rate*(Aster.i*p)+0.125*((Aster.j*p)*p)-0.0625*(p*(Aster.k*p));
}
native function element<Sheared> sheared_rhs(element<Sheared> p,real rate) {
    element<Sheared> forcing=0.125-0.03125*Sheared.u-0.09375*Sheared.v+0.078125*Sheared.w-0.046875*Sheared.s;
    return forcing+rate*(Sheared.u*p)+0.125*(((Sheared.u+Sheared.v)*p)*p)-0.0625*(p*(Sheared.w*p));
}
ode old_flow(t,pentarnion p;real rate) {
    p'=0.125+0.0625*i-0.09375*j+0.03125*k-0.046875*ell+rate*(i*p)+0.125*((j*p)*p)-0.0625*(p*(k*p));
}
ode new_flow(t,element<Aster> p;real rate) {
    p'=0.125+0.0625*Aster.i-0.09375*Aster.j+0.03125*Aster.k-0.046875*Aster.ell
        +rate*(Aster.i*p)+0.125*((Aster.j*p)*p)-0.0625*(p*(Aster.k*p));
}
ode sheared_flow(t,element<Sheared> p;real rate) {
    p'=0.125-0.03125*Sheared.u-0.09375*Sheared.v+0.078125*Sheared.w-0.046875*Sheared.s
        +rate*(Sheared.u*p)+0.125*(((Sheared.u+Sheared.v)*p)*p)-0.0625*(p*(Sheared.w*p));
}

% y=T*x. In the transformed table, multiply y-space basis columns by
% T^-1 before multiplying in the original table, then apply T to the output.
matrix T=[1,0,0,0,0;0,1,1,0,0;0,0,1,0,0;0,0,0,1,-1;0,0,0,0,1];
matrix Ti=[1,0,0,0,0;0,1,-1,0,0;0,0,1,0,0;0,0,0,1,1;0,0,0,0,1];
assert(norm(T*Ti-eye(5),"fro")==0);
real lambda=0.25;
pentarnion initial=0.25+0.1875*i-0.125*j+0.0625*k-0.09375*ell;
element<Aster> a0=0.25+0.1875*Aster.i-0.125*Aster.j+0.0625*Aster.k-0.09375*Aster.ell;
element<Sheared> y0=0.25+0.0625*Sheared.u-0.125*Sheared.v+0.15625*Sheared.w-0.09375*Sheared.s;
matrix x0=[0.25;0.1875;-0.125;0.0625;-0.09375];
assert(norm(reshape(algebra_coefficients(y0),5,1)-T*x0,"fro")==0);

pentarnion reference_rhs=old_rhs(initial,lambda);
matrix f0=[coeff(reference_rhs,0);coeff(reference_rhs,1);coeff(reference_rhs,2);coeff(reference_rhs,3);coeff(reference_rhs,4)];
matrix f1=reshape(algebra_coefficients(new_rhs(a0,lambda)),5,1);
matrix fy=reshape(algebra_coefficients(sheared_rhs(y0,lambda)),5,1);
matrix J0=jacobian(old_rhs,initial,options(parameters=options(rate=lambda)));
matrix J1=jacobian(new_rhs,a0,options(parameters=options(rate=lambda)));
matrix Jy=jacobian(sheared_rhs,y0,options(parameters=options(rate=lambda)));

solution run0=odesolve(old_flow,p=initial,rate=lambda,t0=0,t1=.35,sample_step=.025,
    method="bdf",jacobian="analytic",rtol=1e-10,atol=1e-12);
solution run1=odesolve(new_flow,p=a0,rate=lambda,t0=0,t1=.35,sample_step=.025,
    method="bdf",jacobian="analytic",rtol=1e-10,atol=1e-12);
solution runy=odesolve(sheared_flow,p=y0,rate=lambda,t0=0,t1=.35,sample_step=.025,
    method="bdf",jacobian="analytic",rtol=1e-10,atol=1e-12);
integer points=numel(run0.t);
matrix trajectory0=zeros(points,5);
matrix trajectory1=zeros(points,5);
matrix trajectoryy=zeros(points,5);
for (row=1:points) {
    for (cell=0:4) {
        trajectory0(row,cell+1)=coeff(run0.p(row),cell);
        trajectory1(row,cell+1)=coeff(run1.p(row),cell);
        trajectoryy(row,cell+1)=coeff(runy.p(row),cell);
    }
}

real rhs_error=norm(f1-f0,"fro");
real jac_error=norm(J1-J0,"fro");
real traj_error=norm(trajectory1-trajectory0,"fro");
real rhs_cov=norm(fy-T*f0,"fro");
real jac_cov=norm(Jy-T*J0*Ti,"fro");
real traj_cov=norm(trajectoryy-trajectory0*transpose(T),"fro");
display("Binary64 imported versus built-in field, Jacobian, trajectory residuals",
    rhs_error,jac_error,traj_error);
display("Binary64 covariance field, Jacobian, trajectory residuals",rhs_cov,jac_cov,traj_cov);
display("Within tolerance (field/Jacobian 1e-12 and trajectory 1e-8)",
    rhs_error<1e-12 && jac_error<1e-12 && traj_error<1e-8 &&
    rhs_cov<1e-12 && jac_cov<1e-12 && traj_cov<1e-8);

