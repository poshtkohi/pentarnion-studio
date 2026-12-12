% A single equation forces multiple nonlinear constraints under differentiation.
syms x y z t a real;
record finite=sympoly("differential_decompose",[y^2-2;z^2-3;0],[x;y;z],options(constraint=x));
assert(finite.complete==1 && finite.component_count==1);
record capped=sympoly("differential_decompose",[y^2-2;z^2-3;0],[x;y;z],
    options(constraint=x,max_closure=1));
assert(capped.outcome=="partial_decomposition" && capped.complete==0);
mathdisplay(finite.value);

% Multiple constraints give a nonlinear positive-dimensional prime over Q.
record curve=sympoly("differential_decompose",[x^3-a^2;y^5-a^3],[x;y],
    options(constraints=[x^3-a^2;y^5-a^3],parameters=a));
assert(curve.complete==1 && curve.component_count==1 && curve.constraint_count==2);
mathdisplay(curve.value);

% Explicit time must be differentiated. The two equations describe a moving branch.
record moving=sympoly("differential_decompose",[y;1],[x;y],
    options(constraints=[x-t^2/2;y-t],time=t));
assert(moving.complete==1 && moving.component_count==1 && moving.time_symbol=="t");
record impossible=sympoly("differential_decompose",symexactmatrix("[0;1]"),[x;y],
    options(constraints=[x-t^2/2;y-t],time=t));
assert(impossible.outcome=="no_admissible_branch" && impossible.complete==1);

% Embedded algebraic components must not be reported as minimal differential primes.
record embedded=sympoly("differential_decompose",[a/a-1;0],[x;y],
    options(constraints=[x*(x+y);x*y],parameters=a));
assert(embedded.complete==1 && embedded.component_count==1);
assert(symzero(embedded.domain_factor-a)=="proved");
mathdisplay(embedded.value);

% A repeated seed x^8 specifies x=0 locally, which is impossible for x'=1.
record powered=sympoly("differential_decompose",symexactmatrix("[1;0]"),[x;y],
    options(constraints=[x^8;y],max_closure=1));
assert(powered.complete==1 && powered.outcome=="no_admissible_branch");
assert(powered.seed_reduction_count==1);
display(powered.seed_reductions);

% Removing repeated powers still retains both distinct stationary branches.
record both=sympoly("differential_decompose",symexactmatrix("[0;0]"),[x;y],
    options(constraints=[(x^2-1)^4;y^3],max_closure=0));
assert(both.complete==1 && both.component_count==2 && both.seed_reduction_count==2);
mathdisplay(both.value);
