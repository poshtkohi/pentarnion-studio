tensor<gaussian_rational,4> entries=tensor((gaussian_rational("1+I"),gaussian_rational("2-I"),
    gaussian_rational("I"),gaussian_rational("3+2*I")),[4],"gaussian_rational");
tensor<mpcomplex,2> sparse_rhs=tensor((mpcomplex("7",95),mpcomplex("5+8*I",95)),[2],"mpcomplex");
record sparse_fit=mpsparsegmres([1,1,2,2],[1,2,1,2],entries,sparse_rhs,95,
    options(preconditioner="jacobi",restart=4,rtol=rational("1e-65")));
assert(sparse_fit.converged==1 && sparse_fit.has_tensor_outputs==1);
assert(sparse_fit.diagnostic_norm=="complex_modulus_infinity_norm");
mpreal tolerance=mpreal("1e-62",95);
assert(abs(sparse_fit.value_tensor(1,1)-mpcomplex("1-I",95))<tolerance);
assert(abs(sparse_fit.value_tensor(2,1)-mpcomplex("2+I",95))<tolerance);

syms z w complex;
mpcomplex imag_unit=mpcomplex("I",95);
mpcomplex slope=mpcomplex("2-I",95);
symbolic_matrix action=[conj(z)+imag_unit*w;z+slope*w];
tensor<mpcomplex,2> callback_rhs=tensor((mpcomplex("2+I",95),mpcomplex("4-3*I",95)),[2],"mpcomplex");
record free=mpoperatorgmres(action,[z;w],callback_rhs,95,options(restart=4,rtol=rational("1e-65")));
assert(free.converged==1 && free.operator_kind=="matrix_free_symbolic_tape");
assert(abs(free.value_tensor(1,1)-mpcomplex("1+I",95))<tolerance);
assert(abs(free.value_tensor(2,1)-mpcomplex("2-I",95))<tolerance);
mathdisplay(free.value);
