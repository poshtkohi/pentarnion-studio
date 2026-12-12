% M has a zero leading entry and a different row and column ordering.
% Its inverse maps the nonlinear forcing to x'=-1000*x^2 and y'=1.
syms x y t real;
symbolic_model stiff=symode([2;3-1000*x^2],[x;y],t);
symbolic_matrix mass=symexactmatrix("[0,2;1,3]");
tensor<bigint,2> large_initial=tensor(bigint(1),[2]);
large_initial(2)=bigint("2^100");
symbolic_matrix steps=symexactmatrix("[0;1/1000;1/100]");
record flow=mpodesolve(stiff,large_initial,steps,
    options(method="radau",mass=mass,tangent=1,digits=85,atol="1e-13",rtol="1e-13"));
assert(flow.execution=="completed" && flow.mass_matrix_kind=="constant_nonsingular");
assert(flow.mass_real_coordinate_rank==2 && flow.has_tensor_tangent==1);
assert(abs(flow.values_tensor(3,1)-mpreal("1/11",85))<mpreal("2e-12",85));
assert(abs(flow.values_tensor(3,2)-mpreal("2^100+1/100",85))<mpreal("1e-55",85));
assert(abs(flow.tangent_tensor(3,1,1)-mpreal("1/121",85))<mpreal("2e-12",85));

% These rows differ below binary64 resolution. Use the precision of the
% mass entries even though the initial coordinates and times are ordinary.
tensor<mpreal,2,2> small_pivot=tensor(mpreal("1",85),[2,2]);
small_pivot(2,2)=mpreal("1+1e-45",85);
symbolic_model constant_force=symode(symexactmatrix("[2;2+1e-45]"),[x;y],t);
record pivot_flow=mpodesolve(constant_force,[0;0],[0;1],
    options(mass=small_pivot,tensor_outputs=1,atol="1e-20",rtol="0"));
assert(pivot_flow.execution=="completed" && pivot_flow.digits==85);
assert(abs(pivot_flow.values_tensor(2,1)-1)<mpreal("1e-35",85));
assert(abs(pivot_flow.values_tensor(2,2)-1)<mpreal("1e-35",85));
mathdisplay(flow.values_tensor(3,2)-mpreal("2^100",85));
