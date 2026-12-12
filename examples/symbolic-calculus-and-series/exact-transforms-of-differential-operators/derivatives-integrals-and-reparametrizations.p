% Every local solution of x*f'(x)-f(x)=0 is a multiple of x on x != 0.
syms x real;
symbolic_matrix original=[-1;x];
record slope=sympoly("operator_transform",original,x,options(operation="derivative"));
record antiderivative_model=sympoly("operator_transform",original,x,options(operation="antiderivative"));
assert(slope.result_order==1 && symzero(slope.value(1))=="proved");
assert(symzero(slope.value(2)-1)=="proved");
assert(antiderivative_model.result_order==2 && symzero(antiderivative_model.value(1))=="proved");
assert(symzero(antiderivative_model.value(2)+1)=="proved");
assert(symzero(antiderivative_model.value(3)-x)=="proved");
mathdisplay(antiderivative_model.value);

% Pull back by x^2-1. The new singular points are where x^2-1 vanishes.
record composed=sympoly("operator_transform",original,x,
    options(operation="polynomial_pullback",map=x^2-1));
assert(composed.result_order==1 && composed.verification=="algebraic_certificate_verified");
assert(symzero(composed.value(1)+2*x)=="proved");
assert(symzero(composed.value(2)-x^2+1)=="proved");
mathdisplay(composed.value);
display(composed.conditions);