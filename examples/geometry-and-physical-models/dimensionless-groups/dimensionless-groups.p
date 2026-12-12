% Buckingham Pi groups from the stated dimension matrix.
use_algebra("A_gamma",gamma=1);
% Columns are dynamic viscosity, density, speed, length.
% Rows are mass, length and time.
symbolic_matrix D=symexact([1,1,0,0;-1,-3,1,1;-1,0,-1,0]);
record reynolds=symadvanced("dimensionless_groups",D);
assert(reynolds.execution=="completed" && reynolds.verification=="exact_identity_checked");
assert(reynolds.dimension_rank==3 && reynolds.groups==1 && reynolds.quantities==4);
assert(symzero(reynolds.value(1,1)+1)=="proved");
assert(symzero(reynolds.value(2,1)-1)=="proved");
assert(symzero(reynolds.value(3,1)-1)=="proved");
assert(symzero(reynolds.value(4,1)-1)=="proved");
display("Reynolds number: viscosity^-1 * density * speed * length");
mathdisplay(reynolds);

% Exact fractional dimensions. Each output column is scaled to primitive integers.
symbolic_matrix Dfrac=[symexact("2/3"),symexact("1/3"),symexact("1/3")];
record fractional=symadvanced("dimensionless_groups",Dfrac);
assert(fractional.groups==2);
assert(symzero(fractional.value(1,1)+1)=="proved");
assert(symzero(fractional.value(2,1)-2)=="proved");
assert(symzero(fractional.value(3,2)-2)=="proved");
display("Primitive integer exponent columns for fractional input dimensions");
mathdisplay(fractional);

record independent=symadvanced("dimensionless_groups",symexact([1,0;0,1]));
assert(independent.execution=="completed" && independent.groups==0);
