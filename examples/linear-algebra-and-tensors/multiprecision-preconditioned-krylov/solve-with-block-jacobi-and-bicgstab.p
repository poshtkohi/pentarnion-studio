syms z w complex;
mpcomplex imaginary_unit=mpcomplex("I",90);
symbolic_matrix F=[conj(z)+imaginary_unit*w;z+(2-imaginary_unit)*w];
tensor<mpcomplex,2> b=tensor((mpcomplex("2+I",90),mpcomplex("4-3*I",90)),[2],"mpcomplex");
record block=mpoperatorgmres(F,[z;w],b,90,
    options(preconditioner="jacobi",restart=4,rtol=rational("1e-58")));
assert(block.converged==1 && block.preconditioner=="jacobi");
assert(abs(block.value_tensor(1,1)-mpcomplex("1+I",90))<mpreal("1e-55",90));
assert(abs(block.value_tensor(2,1)-mpcomplex("2-I",90))<mpreal("1e-55",90));

record iterative=mpoperatorbicgstab(F,[z;w],b,90,
    options(preconditioner="jacobi",restart=8,rtol=rational("1e-58")));
assert(iterative.converged==1);
assert(abs(iterative.value_tensor(1,1)-block.value_tensor(1,1))<mpreal("1e-55",90));
assert(abs(iterative.value_tensor(2,1)-block.value_tensor(2,1))<mpreal("1e-55",90));

% A nonsymmetric sparse solve with a precision-tensor RHS.
tensor<mpreal,2> rhs=tensor((mpreal("8",90),mpreal("-1",90)),[2],"mpreal");
record sparse_fit=mpsparsebicgstab([1,1,2,2],[1,2,1,2],symexact([4;2;1;-1]),rhs,90,
    options(preconditioner="jacobi",rtol=rational("1e-58"),restart=8));
assert(sparse_fit.converged==1 && sparse_fit.has_tensor_outputs==1);
assert(abs(sparse_fit.value_tensor(1,1)-mpreal("1",90))<mpreal("1e-55",90));
assert(abs(sparse_fit.value_tensor(2,1)-mpreal("2",90))<mpreal("1e-55",90));
mathdisplay(sparse_fit.value);
