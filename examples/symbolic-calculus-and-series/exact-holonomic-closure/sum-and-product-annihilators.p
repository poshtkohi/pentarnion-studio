% Recover equations for sums and products without substituting the explicit solutions.
syms x real;
symbolic_matrix exp_equation=symexact([-1;1]);
symbolic_matrix linear_equation=[-1;x];
record combined_sum=sympoly("operator_closure",exp_equation,x,
    options(right=linear_equation,operation="sum"));
record combined_product=sympoly("operator_closure",exp_equation,x,
    options(right=linear_equation,operation="product"));
assert(combined_sum.result_order==2 && combined_product.result_order==1);
assert(combined_product.verification=="algebraic_certificate_verified");
assert(symzero(combined_sum.value(1)-1)=="proved");
assert(symzero(combined_sum.value(2)+x)=="proved");
assert(symzero(combined_sum.value(3)-x+1)=="proved");
assert(symzero(combined_product.value(1)+x+1)=="proved");
assert(symzero(combined_product.value(2)-x)=="proved");
mathdisplay(combined_sum.value);
mathdisplay(combined_product.value);
display(combined_product.conditions);