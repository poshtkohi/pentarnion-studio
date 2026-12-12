syms a x y real;
symbolic_matrix f=symexactmatrix("[1;1;1]");
% In characteristic two, a^2+a+1=0 defines the four-element field.
record reductions=sympoly("field_ideal",[x-a*y;y^2+y+1],a,
    options(prime=2,modulus=f,parameters=[x;y],mode="normal_form",query=[x^2+x*y+y^2;x]));
assert(reductions.execution=="completed" && reductions.field_degree==2 && reductions.prime==2);
assert(reductions.membership_count==1 && symzero(reductions.value(1))=="proved");

% The polynomial x^2+a has zero derivative but is not square-free.
record layers=sympoly("field_ideal",x^2+a,a,
    options(prime=2,modulus=f,parameters=x,mode="squarefree"));
assert(layers.execution=="completed" && symzero(layers.multiplicities(1)-2)=="proved");
assert(symzero(layers.value(1)-(x+1+a))=="proved");

record common=sympoly("field_ideal",[layers.value(1);x+1+a],a,
    options(prime=2,modulus=f,parameters=x,mode="gcd"));
assert(symzero(common.value(1)-(x+1+a))=="proved");
record split=sympoly("field_ideal",x^2+x+1,a,
    options(prime=2,modulus=f,parameters=x,mode="factor"));
assert(split.execution=="completed");
assert(symzero(split.multiplicities(1)-1)=="proved" && symzero(split.multiplicities(2)-1)=="proved");
record eliminant=sympoly("field_ideal",[x-a;x+1],a,
    options(prime=2,modulus=f,parameters=x,mode="resultant"));
assert(symzero(eliminant.value(1)-(1+a))=="proved");
mathdisplay(reductions.basis);
mathdisplay(layers.value);
