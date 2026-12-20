% Choose u = gain*(x*(1-x)+y*(1-y)). The PDE source and the
% values along the rim must both change when gain changes.
function record solve_plate(real h) {
    record grid=cadmesh(cadrectangle(0,0,1,1),h);
    record m=mpcomponent(mpmodel("Manufactured field"),"plate",grid);
    m=mpselect(m,"rim","boundary");
    m=mpparameter(m,"gain",1,"1");
    m=mpunknown(m,"u",options(initial=0));
    m=mpessential(m,"u","rim","gain*(x*(1-x)+y*(1-y))");
    m=mpweak(m,"u",options(value="-4*gain",dx="u_x",dy="u_y"));
    return mpweaksolve(m,options(sensitivity="gain",increment=0.0001,check_tangent=true));
}

record fine=solve_plate(0.075);
record medium=solve_plate(0.15);
record coarse=solve_plate(0.30);
string exact="x*(1-x)+y*(1-y)";
record a=mpverify(fine,exact);
record b=mpverify(medium,exact);
record c=mpverify(coarse,exact);

% Estimate a representative length from nodal density on a unit square.
% The slope of log(error) against log(h) should approach two.
matrix h=[1/sqrt(fine.dofs),1/sqrt(medium.dofs),1/sqrt(coarse.dofs)];
matrix err=[a.l2_error,b.l2_error,c.l2_error];
real rate=mporder(h,err);
assert(err(1)<err(2) && err(2)<err(3) && rate>1.5 && rate<2.7);
% Linearity in gain implies that du/dgain equals u at gain = 1.
assert(norm(fine.sensitivity-fine.values)<1e-7);
assert(fine.tangent_error<1e-7 && abs(fine.integral-1/3)<0.01);
display("Fine mesh report",a.report);
display("Estimated order",rate,"Sensitivity error",norm(fine.sensitivity-fine.values));

figure(1);
clf();
subplot(1,2,1);
mpplot(fine);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x");
ylabel("y");
title("Manufactured field");
subplot(1,2,2);
plot(log(h),log(err));
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("log of mesh length");
ylabel("log of L2 error");
title("Convergence on three meshes");
