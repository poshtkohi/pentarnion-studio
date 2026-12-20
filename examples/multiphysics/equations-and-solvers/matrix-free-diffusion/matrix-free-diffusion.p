% Zero normal flux on the unit square. The positive linear reaction
% fixes the constant mode even without prescribed boundary values.
record grid=cadmesh(cadrectangle(0,0,1,1),0.12);
record m=mpcomponent(mpmodel("Nonlinear diffusion"),"square",grid);
m=mpunknown(m,"u",options(initial="0"));

% Manufacture a cosine field. Its negative Laplacian is 2*pi^2
% times the field, and the normal derivative vanishes on the rim.
m=mpweak(m,"u",options(dx="u_x",dy="u_y",
    value="u+u^3-(2*pi^2+1)*cos(pi*x)*cos(pi*y)-(cos(pi*x)*cos(pi*y))^3"));

% GMRES uses Jacobian actions. A second solve assembles a matrix
% for the algebraic multigrid preconditioner only.
record plain=mpweaksolve(m,options(method="newton_krylov",preconditioner="none"));
record sol=mpweaksolve(m,options(method="newton_krylov",preconditioner="amg",check_tangent=true));
record err=mpverify(sol,"cos(pi*x)*cos(pi*y)");
assert(err.l2_error<0.05 && sol.tangent_error<1e-5);
assert(sol.residual<1e-7 && plain.residual<1e-7);
assert(norm(plain.values-sol.values)<1e-5);
display("GMRES iterations without and with multigrid",plain.linear_iterations,sol.linear_iterations);
display("L2 error and tangent discrepancy",err.l2_error,sol.tangent_error);

figure(1);
clf();
subplot(1,2,1);
mpplot(sol);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x");
ylabel("y");
title("Diffusion with cubic reaction");
subplot(1,2,2);
matrix steps=linspace(0,numel(sol.history)-1,numel(sol.history));
plot(steps,log10(sol.history+1e-18));
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Newton iteration");
ylabel("log10 residual");
title("Convergence with multigrid");
