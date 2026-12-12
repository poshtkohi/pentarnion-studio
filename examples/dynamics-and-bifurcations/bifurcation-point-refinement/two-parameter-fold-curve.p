% The fold of x' = mu + nu^2 - x^2 lies on mu = -nu^2.
clc; clear; close("all");
ode parabola_fold(t, real x; real mu, real nu) {
    x' = mu + nu*nu - x*x;
}
record seed = refinebifurcation(parabola_fold,[0],options(
    kind="fold",parameter="mu",parameters=options(mu=0,nu=0),tolerance=1e-9,
    curve=options(parameter="nu",points=16,step=.08,max_step=.08)));
record locus = seed.curve;
assert(locus.completed==1 && locus.rows==16);
assert(abs(locus.primary_parameter(end)+locus.secondary_parameter(end)^2)<1e-8);
display("Fold parameter pairs (nu, mu):", [locus.secondary_parameter,locus.primary_parameter]);
display("Corrector residuals:", locus.residuals);
figure(1);
branchplot(locus);
xlabel("Secondary parameter nu");
ylabel("Primary parameter mu");
title("Two-parameter fold curve");
