% A periodic reaction-diffusion system on the unit square
use_algebra("A_gamma", gamma=1);
pentarnion A = 1 + i + j + ell;

% Keep the order of the products in the reaction term.
native function pentarnion reaction(pentarnion p,
    real t, real x, real y, pentarnion A) {
    return -0.2*p + 0.5*(A*p - p*A);
}

matrix x = (0:63)/64;
matrix y = (0:63)/64;
[matrix X, matrix Y] = meshgrid(x, y);
real w = 2*acos(-1);
matrix initial = 0.2*sin(w*X).*cos(w*Y)*i
               + 0.1*cos(w*(X+Y))*j
               + 0.2*sin(w*Y)*ell;

% Advance all five coefficients together.
record field = pdesolve2(reaction, x, y, initial,
    options(parameters=options(A=A), boundary="periodic",
        integrator="imex_euler", diffusion=0.01,
        length_x=1, length_y=1, t1=0.5, threads=4,
        time_step=0.005, sample_step=0.1));

integer last = size(field.t, 1);
matrix u = pdeslice(field, last, 1);
matrix v = pdeslice(field, last, 2);
display("Spatial grid", field.nx, field.ny);
display("Saved time points", last);
display("Native workers", field.threads_used);

figure(1, "Name", "Pentarnion reaction and diffusion",
    "NumberTitle", "off");
subplot(2,2,1);
surf(x,y,u);
plotstyle(options(context_visible=0));
title("$p_i(x,y)$"); xlabel("$x$"); ylabel("$y$");
subplot(2,2,2);
surf(x,y,v);
plotstyle(options(context_visible=0));
title("$p_j(x,y)$"); xlabel("$x$"); ylabel("$y$");
subplot(2,2,3);
imagesc(x,y,u);
plotstyle(options(context_visible=0));
title("Plan view $\\quad p_i(x,y)$"); xlabel("$x$"); ylabel("$y$");
subplot(2,2,4);
imagesc(x,y,v);
plotstyle(options(context_visible=0));
title("Plan view $\\quad p_j(x,y)$"); xlabel("$x$"); ylabel("$y$");

