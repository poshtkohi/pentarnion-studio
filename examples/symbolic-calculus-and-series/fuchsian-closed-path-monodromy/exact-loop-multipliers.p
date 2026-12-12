% Continue y' = (1/(3*z) + 1/(2*(z-3)) - 1/(4*(z-1)))*y.
symbolic_matrix diamond_path=symexactmatrix("[-2,0;0,-2;2,0;0,2;-2,0]");
symbolic_matrix punctures=symexactmatrix("[0,0,1/3;3,0,1/2;1,0,-1/4]");
record loop_proof=symadvanced("fuchsian_monodromy",diamond_path,punctures);
assert(loop_proof.outcome=="certified" && loop_proof.edge_count==4);
assert(symzero(loop_proof.value-symexact("1/12"))=="proved");
assert(symzero(loop_proof.multiplier_order-12)=="proved");
assert(symzero(loop_proof.winding_numbers(1)-1)=="proved");
assert(symzero(loop_proof.winding_numbers(2))=="proved");
assert(symzero(loop_proof.winding_numbers(3)-1)=="proved");
mathdisplay(loop_proof.value);
display(loop_proof.multiplier);

symbolic_matrix reversed_path=symexactmatrix("[-2,0;0,2;2,0;0,-2;-2,0]");
record reverse_proof=symadvanced("fuchsian_monodromy",reversed_path,punctures);
assert(symzero(reverse_proof.total_turns+symexact("1/12"))=="proved");
assert(symzero(reverse_proof.value-symexact("11/12"))=="proved");
mathdisplay(reverse_proof.value);

record pole_contact=symadvanced("fuchsian_monodromy",diamond_path,symexactmatrix("[-1,-1,1]"));
assert(pole_contact.outcome=="pole_on_path" && pole_contact.has_value==0);
assert(pole_contact.bad_pole==1 && pole_contact.bad_edge==1);
display(pole_contact.text);
