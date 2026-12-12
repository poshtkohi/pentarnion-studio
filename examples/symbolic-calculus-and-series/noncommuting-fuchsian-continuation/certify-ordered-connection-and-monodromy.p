% The E12 and E23 residues have a nonzero commutator E13.
use_algebra("A_gamma",gamma=1);
symbolic_matrix poles=symexactmatrix("[0,0;1,0]");
symbolic_matrix residues=symexactmatrix("[0,1,0;0,0,0;0,0,0;0,0,0;0,0,1;0,0,0]");
symbolic_matrix open_path=symexactmatrix("[2,0;3,0]");
record connected=symadvanced("fuchsian_matrix_transport",open_path,poles,residues,options(bits=128));
assert(connected.outcome=="enclosed" && connected.path_kind=="connection");
assert(connected.evidence=="interval_certified" && connected.matrix_order==3);
% Row 2 certifies entry (1,2), which equals log(3/2) on this path.
assert(symtruth(sympredicate("gt",connected.value(2,1)-symexact("405/1000")))=="true");
assert(symtruth(sympredicate("lt",connected.value(2,2)-symexact("406/1000")))=="true");
display(connected.text);

symbolic_matrix left_first=symexactmatrix("[1/2,1/2;-1/2,1/2;-1/2,-1/2;1/2,-1/2;1/2,1/2;1/2,-1/2;3/2,-1/2;3/2,1/2;1/2,1/2]");
symbolic_matrix right_first=symexactmatrix("[1/2,1/2;1/2,-1/2;3/2,-1/2;3/2,1/2;1/2,1/2;-1/2,1/2;-1/2,-1/2;1/2,-1/2;1/2,1/2]");
record left=symadvanced("fuchsian_matrix_transport",left_first,poles,residues,options(bits=96));
record right=symadvanced("fuchsian_matrix_transport",right_first,poles,residues,options(bits=96));
assert(left.evidence=="interval_certified" && right.evidence=="interval_certified");
assert(left.path_kind=="monodromy" && right.path_kind=="monodromy");
% Right first minus left first changes entry (1,3) by -4*pi^2.
assert(symtruth(sympredicate("lt",right.value(3,2)-left.value(3,1)+39))=="true");
assert(symtruth(sympredicate("gt",right.value(3,1)-left.value(3,2)+40))=="true");
display(left.text);
display(right.text);

% The horizontal crossing hits both declared poles.
symbolic_matrix crossing=symexactmatrix("[-1,0;2,0]");
record refused=symadvanced("fuchsian_matrix_transport",crossing,poles,residues);
assert(refused.outcome=="path_meets_pole" && refused.bad_edge==1 && refused.has_value==0);
display(refused.diagnostic);
