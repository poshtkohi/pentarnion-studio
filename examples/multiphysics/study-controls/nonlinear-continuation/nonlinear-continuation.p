% Turn up the forcing in six increments. The previous equilibrium
% supplies the initial state for each successive Newton solve.
record grid=cadmesh(cadrectangle(0,0,1,1),0.095);
record m=mpcomponent(mpmodel("Cubic reaction"),"square",grid);
m=mpselect(m,"rim","boundary");
m=mpparameter(m,"load",1,"1");
m=mpunknown(m,"u",options(initial="0"));

% The source is chosen so that u=16*load*x*(1-x)*y*(1-y).
% Its negative Laplacian is 32*load*(x*(1-x)+y*(1-y)).
m=mpweak(m,"u",options(dx="u_x",dy="u_y",
    value="u^3-32*load*(x*(1-x)+y*(1-y))-(16*load*x*(1-x)*y*(1-y))^3"));
m=mpessential(m,"u","rim",0);
record sol=mpweaksolve(m,options(method="newton",continuation="load",parameters=linspace(0,3,7)));

% Integrate the manufactured field over the square at every load.
% The exact integral is 4*load/9, including zero at the first step.
matrix discrepancy=abs(sol.integrals-4*sol.parameters/9);
record err=mpverify(sol,"48*x*(1-x)*y*(1-y)");
matrix peak_error=max(discrepancy);
assert(numel(sol.parameters)==7 && peak_error(1)<0.06);
assert(err.l2_error<0.08 && sol.residual<1e-7);
display("Load, integral, Newton steps",[sol.parameters,sol.integrals,sol.iterations_per_step]);
display("Final L2 error",err.l2_error);

figure(1);
clf();
subplot(1,2,1);
mpplot(sol);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x");
ylabel("y");
title("Field at load 3");
subplot(1,2,2);
plot(sol.parameters,discrepancy);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Load");
ylabel("Absolute integral error");
title("Verification at each load");
