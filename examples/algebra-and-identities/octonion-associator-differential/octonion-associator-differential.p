% Differentiate an explicitly bracketed octonion associator.
algebra O=builtin_algebra("octonion");
syms u v w real;
a=symfromcomponents([0;u;0;0;0;0;0;0],O);
b=symfromcomponents([0;0;0;v;0;0;0;0],O);
c=symfromcomponents([0;0;0;0;w;0;0;0],O);
F=(a*b)*c-a*(b*c);
symbolic_matrix base_components=symcomponents(F);
assert(symzero(base_components(7)-2*u*v*w)=="proved");

% The mixed composition uses fixed directions, so its seventh coordinate is 2.
mixed=symfrechet(F,[u;v;w],[1;0;0],[0;1;0],[0;0;1]);
symbolic_matrix mixed_components=symcomponents(mixed);
assert(symzero(mixed_components(7)-2)=="proved");

% In each row, the last differentiated coordinate varies fastest.
symbolic_matrix second=symfrechet(F,[u;v;w],options(order=2));
symbolic_matrix third=symfrechet(F,[u;v;w],options(order=3));
assert(symzero(second(7,2)-2*w)=="proved");
assert(symzero(third(7,6)-2)=="proved");
assert(symzero(third(7,22)-2)=="proved");
assert(symzero(third(7,1))=="proved");

mathdisplay(mixed_components);
