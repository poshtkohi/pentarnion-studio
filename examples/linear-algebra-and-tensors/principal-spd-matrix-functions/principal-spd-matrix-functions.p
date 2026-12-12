% A has eigenvalues 1 and 9. Its principal root has diagonal 2 and off-diagonal 1.
symbolic_matrix A=symexactmatrix("[5,4;4,5]");
record root_bounds=symadvanced("complex_matrix_function",A,options(function="sqrt",bits=160));
assert(root_bounds.verification=="interval_certified");
assert(symtruth(sympredicate("le",root_bounds.value(1,1)-2))=="true");
assert(symtruth(sympredicate("ge",root_bounds.value(1,2)-2))=="true");
assert(symtruth(sympredicate("le",root_bounds.value(2,1)-1))=="true");
assert(symtruth(sympredicate("ge",root_bounds.value(2,2)-1))=="true");
mathdisplay(root_bounds.value);

% The same matrix has principal logarithm with every entry equal to log(3).
record log_bounds=symadvanced("complex_matrix_function",A,options(function="log",bits=160));
assert(log_bounds.verification=="interval_certified");
assert(evalf(log_bounds.value(1,1))>1.09861 && evalf(log_bounds.value(1,2))<1.09862);
mathdisplay(log_bounds.value);

% I+5J has a repeated eigenvalue, and (I+J)^2=I+5J for 3x3 all-ones J.
symbolic_matrix repeated=symexactmatrix("[6,5,5;5,6,5;5,5,6]");
record repeated_root=symadvanced("complex_matrix_function",repeated,options(function="sqrt",bits=128));
assert(repeated_root.verification=="interval_certified");
assert(symtruth(sympredicate("le",repeated_root.value(5,1)-2))=="true");
assert(symtruth(sympredicate("ge",repeated_root.value(5,2)-2))=="true");
mathdisplay(repeated_root.value);
