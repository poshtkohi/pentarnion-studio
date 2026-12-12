% Two rational commuting residues at poles enclosed by the counterclockwise square.
symbolic_matrix path=symexactmatrix("[-2,-2;2,-2;2,2;-2,2;-2,-2]");
symbolic_matrix reverse_path=symexactmatrix("[-2,-2;-2,2;2,2;2,-2;-2,-2]");
symbolic_matrix poles=symexactmatrix("[0,0;1,0]");
symbolic_matrix residues=symexactmatrix("[0,1,0;0,0,1;0,0,0;0,0,1;0,0,0;0,0,0]");
symbolic exact_pi=symexact("pi");
record loop=symadvanced("fuchsian_matrix_monodromy",path,poles,residues);
assert(loop.outcome=="certified" && loop.matrix_order==3 && loop.nilpotence_index==3);
assert(symzero(loop.value(1,3)+2*exact_pi^2)=="proved");
assert(symzero(loop.imaginary_value(1,2)-2*exact_pi)=="proved");
assert(symzero(loop.imaginary_value(1,3)-2*exact_pi)=="proved");
mathdisplay(loop.value);
mathdisplay(loop.imaginary_value);

% The reverse loop inverts the certified exponential.
record back=symadvanced("fuchsian_matrix_monodromy",reverse_path,poles,residues);
assert(symzero(back.value(1,3)-loop.value(1,3))=="proved");
assert(symzero(back.imaginary_value(1,3)+loop.imaginary_value(1,3))=="proved");

% A pair of noncommuting residues gives a partial result with the path windings.
symbolic_matrix incompatible=symexactmatrix("[0,1,0;0,0,0;0,0,0;0,0,0;1,0,0;0,0,0]");
record unresolved=symadvanced("fuchsian_matrix_monodromy",path,poles,incompatible);
assert(unresolved.execution=="partial" && unresolved.outcome=="noncommuting_residues");
