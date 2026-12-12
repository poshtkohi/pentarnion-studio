% For x'=sin(t), x(0)=0, the analytic solution is 1-cos(t).
syms x t real;
record forced=sympoly("certify_nonlinear_flow",sin(t),[x;t],
    options(initial=symexact(0),time=1,non_autonomous=1,variational=1));
assert(forced.outcome=="enclosed" && forced.variational_verified==1);
mathdisplay(forced.value);

% For x'=exp(-x), x(0)=0, the backward endpoint is log(3/4).
record reverse=sympoly("certify_nonlinear_flow",exp(-x),x,
    options(initial=symexact(0),time=rational("-1/4"),variational=1));
assert(reverse.outcome=="enclosed" && reverse.variational_verified==1);
mathdisplay(reverse.variation);

% A nonanalytic logarithm boundary leaves only the certified prefix.
record boundary=sympoly("certify_nonlinear_flow",log(1-t),[x;t],
    options(initial=symexact(0),time=2,non_autonomous=1,pieces=4));
assert(boundary.outcome=="inconclusive" && boundary.certified_steps>0);
display(boundary.certified_time);
