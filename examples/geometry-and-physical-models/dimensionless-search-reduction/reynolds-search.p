% One column per quantity: speed, length, kinematic viscosity.
symbolic_matrix D=symexactmatrix("[1,1,2;-1,0,-1]");
symbolic_matrix candidates=symexactmatrix("[1,2,1/10;2,3,3/10;1,3,1/10;3,4,2/5]");
record reduction=symadvanced("reduce_dimensionless_search",D,candidates);
assert(reduction.has_value==1 && reduction.groups==1 && reduction.class_count==2);
assert(reduction.candidate_count==4 && reduction.discarded_count==2);
symbolic_matrix partition=reduction.value;
assert(evalf(partition(2,1))==1 && evalf(partition(2,2))==1);
assert(evalf(partition(4,1))==2 && evalf(partition(4,2))==3);
symbolic_matrix exponents=reduction.group_exponents;
assert(symzero(exponents(1,1)+exponents(2,1)+2*exponents(3,1))=="proved");
assert(symzero(-exponents(1,1)-exponents(3,1))=="proved");
mathdisplay(partition);
mathdisplay(exponents);
mathdisplay(reduction.group_values);
