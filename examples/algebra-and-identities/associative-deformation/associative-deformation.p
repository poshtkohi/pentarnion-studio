% The dual number basis change I+tS swaps the two directions at first order.
algebra Dual=builtin_algebra("dual");
symbolic_matrix phi=symexactmatrix("[0,0,0,0;1,0,0,2]");
record correction=symstructure("associative_deformation",Dual,phi);
assert(correction.outcome=="second_order_lifted" && correction.has_correction==1);
assert(symzero(correction.second_order_defect(2,2)-2)=="proved");
display(correction.text);
mathdisplay(correction.value);

% On the zero product, every direction satisfies the first-order linear test.
% This direction itself is not associative, making its second-order lift fail.
algebra ZeroProduct=import_algebra("zero-product-table.json");
symbolic_matrix nonassociative_direction=symexactmatrix("[0,0,0,0;1,0,0,1]");
record obstruction=symstructure("associative_deformation",ZeroProduct,nonassociative_direction);
assert(obstruction.outcome=="second_order_obstructed" && obstruction.obstruction_verified==1);
assert(obstruction.has_correction==0 && obstruction.linear_rank==0);
assert(symzero(obstruction.witness_pairing)=="disproved");
display(obstruction.text);
mathdisplay(obstruction.left_witness);
