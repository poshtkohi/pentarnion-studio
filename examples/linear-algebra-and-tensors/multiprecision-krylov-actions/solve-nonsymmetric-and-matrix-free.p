% The nonsymmetric sparse system has exact solution [1;2;3].
tensor<rational,3> b=tensor(rational(0,1),[3]);
b(1)=rational(8,1);
b(2)=rational(5,1);
b(3)=rational(17,1);
record sparse_fit=mpsparsegmres([1,1,2,2,3,3],[1,2,2,3,1,3],symexact([4,2,4,-1,2,5]),b,95,
    options(preconditioner="jacobi",restart=3,rtol=rational("1e-65")));
assert(sparse_fit.converged==1 && sparse_fit.has_tensor_outputs==1);
assert(abs(sparse_fit.value_tensor(2,1)-2)<mpreal("1e-64",95));
assert(evalf(sparse_fit.input_residual_inf)<1e-64);

% The callback acts directly on the MPFR Arnoldi vector.
syms x y real;
rational delta=rational("1e-45");
symbolic_matrix F=[x+y;x+y+delta*y];
symbolic_matrix rhs=symexactmatrix("[0;-1e-45]");
record free=mpoperatorgmres(F,[x;y],rhs,120,options(restart=2,rtol=rational("1e-30")));
assert(free.converged==1 && free.operator_kind=="matrix_free_symbolic_tape");
assert(abs(evalf(free.value(1,1)-1))<1e-55);
assert(abs(evalf(free.value(2,1)+1))<1e-55);
mathdisplay(free.value);
mathdisplay(free.input_residual_inf);
