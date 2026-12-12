syms a x y real;
symbolic_matrix f=symexactmatrix("[-2;0;1]");
symbolic_matrix polynomials=[x-a*y;y^2-1];
record reductions=sympoly("field_ideal",polynomials,a,
    options(modulus=f,parameters=[x;y],mode="normal_form",query=[x^2-2;x-1]));
assert(reductions.execution=="completed" && reductions.basis_count==2);
assert(reductions.membership_count==1 && symzero(reductions.value(1))=="proved");

record projection=sympoly("field_ideal",polynomials,a,
    options(modulus=f,parameters=[x;y],mode="eliminate",eliminate_count=1));
assert(projection.basis_count==1 && symzero(projection.value(1)-(y^2-1))=="proved");

record localized=sympoly("field_ideal",(x-a)*y,a,
    options(modulus=f,parameters=[x;y],mode="saturate",saturator=x-a));
assert(localized.basis_count==1 && symzero(localized.value(1)-y)=="proved");

record coincident=sympoly("field_ideal",x-a,a,
    options(modulus=f,parameters=x,mode="intersection",other=x+a));
assert(coincident.basis_count==1 && symzero(coincident.value(1)-(x^2-2))=="proved");
mathdisplay(reductions.basis);
mathdisplay(projection.value);
