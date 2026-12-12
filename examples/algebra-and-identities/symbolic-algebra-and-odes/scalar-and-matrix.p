% Exact scalar arithmetic and assumptions.
syms x y real;
decimal = 0.1*x;
rational = (1/10)*x;
assert(symzero(decimal-rational)=="proved");
assert(symzero(symexact(sqrt(2)*sqrt(2)-2))=="proved");

domain_example = simplify((x^2-1)/(x-1));
domain_example
derivative = diff(domain_example,x);
mathdisplay(derivative);
root_case = assume(sqrt(x^2),x,"nonnegative");
root_case

% Simultaneous replacement preserves the distinct symbol identities.
swapped = symcompose(2*x+y,[x;y],[y;x]);
assert(symzero(swapped-(2*y+x))=="proved");

% Exact symbolic matrix solve, including a necessary row exchange.
matrix_a = symexact([0,1;1,2]);
rhs = [x;y];
solved = symlinsolve(matrix_a,rhs);
assert(symzero(solved(1)-(y-2*x))=="proved");
assert(symzero(solved(2)-x)=="proved");
display("Symbolic matrix solution", solved);
display("Sample value", symnumeric(solved,options(x=3,y=7)));
