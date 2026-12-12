% The x*x product changes by (t^2-t) times the unit.
algebra Truncated=import_algebra("truncated-cubic.json");
syms t real;
symbolic_matrix first_direction=symexactmatrix("[0,0,0,0,-1,0,0,0,0;0,0,0,0,0,0,0,0,0;0,0,0,0,0,0,0,0,0]");
symbolic_matrix second_direction=symexactmatrix("[0,0,0,0,1,0,0,0,0;0,0,0,0,0,0,0,0,0;0,0,0,0,0,0,0,0,0]");
record family=symstructure("polynomial_multiplication_family",Truncated,
    options(parameter=t,first=first_direction,second=second_direction));
assert(family.associativity_status=="isolated_real" && family.associative_root_count==2);
assert(family.commutativity_status=="all_real" && family.unit_status=="all_real");
assert(family.joint_status=="isolated_real" && family.first_nonzero_associator_order==1);
assert(symzero(family.value(1)-t*(t-1))=="proved");
mathdisplay(family.value);
display(family.data);
