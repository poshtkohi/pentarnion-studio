% A rectangular generating set for an integer row lattice.
symbolic_matrix A=symexact([-4,-6;2,8;6,14]);
record result=symadvanced("hermite_form",A);
assert(result.execution=="completed" && result.evidence=="exact_identity_checked");
assert(result.coefficient_domain=="Z" && result.rank==2);
assert(result.transform_determinant==1 || result.transform_determinant==-1);

% A second generation of the same lattice has the same canonical form.
symbolic_matrix B=symexact([6,14;10,30;-2,-8]);
record equivalent=symadvanced("hermite_form",B);
symbolic_matrix difference=equivalent.value-result.value;
symbolic_matrix residual=result.transform*A-result.value;
assert(symzero(difference(1,1)^2+difference(1,2)^2+difference(2,1)^2+difference(2,2)^2)==
       "proved");
assert(symzero(residual(1,1)^2+residual(1,2)^2+residual(2,1)^2+residual(2,2)^2+
               residual(3,1)^2+residual(3,2)^2)=="proved");
assert(symzero(result.value(1,1)-2)=="proved" && symzero(result.value(1,2)-8)=="proved");
assert(symzero(result.value(2,2)-10)=="proved");

display("Canonical integer lattice basis");
mathdisplay(result);
display("Unimodular row transform");
mathdisplay(result.transform);

% Integer coefficients beyond machine precision stay exact.
symbolic_matrix large=symexact([-2^80-1,0;0,2]);
record exact=symadvanced("hermite_form",large);
assert(symzero(exact.value(1,1)-symexact("1208925819614629174706177"))=="proved");
