% Solve -Laplacian(u) = 2*pi^2*sin(pi*x)*sin(pi*y) on the unit square.
% u vanishes along all four sides. A test function v gives the residual
% integral of grad(v) dot grad(u) minus v times the source.
function record solve_square(real h) {
    record grid=cadmesh(cadrectangle(0,0,1,1),h);
    record m=mpcomponent(mpmodel("Poisson equation"),"plate",grid);
    m=mpselect(m,"rim","boundary");
    m=mpunknown(m,"u",options(initial="0"));
    m=mpweak(m,"u",options(value="-2*pi^2*sin(pi*x)*sin(pi*y)",
        dx="u_x",dy="u_y"));
    m=mpessential(m,"u","rim",0);
    return mpweaksolve(m,options(method="newton"));
}

% Each solve starts on a fresh mesh. Verify the finite element field
% against the same continuous reference at all three resolutions.
record coarse=solve_square(0.32);
record medium=solve_square(0.16);
record fine=solve_square(0.08);
string exact="sin(pi*x)*sin(pi*y)";
record a=mpverify(coarse,exact);
record b=mpverify(medium,exact);
record c=mpverify(fine,exact);
matrix sizes=[0.08,0.16,0.32];
matrix errors=[c.l2_error,b.l2_error,a.l2_error];
assert(c.l2_error<b.l2_error && b.l2_error<a.l2_error);
assert(c.l2_error<0.03 && c.max_error<0.04);
display("Requested mesh sizes (m)",sizes);
display("L2 errors",errors);

figure(1);
clf();
subplot(1,2,1);
mpplot(fine);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Finest mesh solution");
subplot(1,2,2);
plot(sizes,errors);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Requested element size (m)");
ylabel("L2 error");
title("Error on three meshes");
