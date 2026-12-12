% Classify t*x^2 + (t-1)/(t+1), where x is the root variable.
syms t real;
symbolic_matrix family=[t;0;(t-1)/(t+1)];
record partition=sympoly("quadratic_root_partition",family,t);
assert(partition.has_value==1);
assert(partition.cell_count==7);
% The ordered boundaries are -1 (excluded), 0 (constant), and 1 (double root).
assert(symzero(partition.value(2,5))=="proved");
assert(symzero(partition.value(4,1))=="proved");
assert(symzero(partition.value(6,4)-2)=="proved");
assert(symzero(partition.value(3,2))=="proved");
assert(symzero(partition.value(3,3)-2)=="proved");
% Reproduce the root count from an exact open-interval sample.
record check_sample=sympoly("quadratic_root_partition",family,t,options(rhs=partition.rational_samples(3,2)));
assert(check_sample.specialized==1);
assert(symzero(check_sample.value(1,2)-partition.value(5,2))=="proved");
display(partition.text);
