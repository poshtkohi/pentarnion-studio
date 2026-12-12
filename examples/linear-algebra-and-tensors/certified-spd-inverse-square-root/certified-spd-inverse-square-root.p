% A has eigenvalues 1 and 9. Its inverse square root has diagonal 2/3 and off-diagonal -1/3.
symbolic_matrix A=symexactmatrix("[5,4;4,5]");
record enclosure=symadvanced("complex_matrix_function",A,options(function="invsqrt",bits=160));
assert(enclosure.verification=="interval_certified");
symbolic_matrix expected=symexactmatrix("[2/3;-1/3;-1/3;2/3]");
for (row=1:4) {
    assert(symtruth(sympredicate("le",enclosure.value(row,1)-expected(row)))=="true");
    assert(symtruth(sympredicate("ge",enclosure.value(row,2)-expected(row)))=="true");
}
mathdisplay(enclosure.value);
