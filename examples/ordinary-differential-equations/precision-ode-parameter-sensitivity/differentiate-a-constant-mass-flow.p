syms x t rate drive real;
symbolic_model model=symode(rate*x+drive,x,t);

% 2*x' = rate*x + drive. Evaluate derivatives where rate=0 and drive=2.
record flow=mpodesolve(model,3,symexactmatrix("[0;1/4]"),options(
    method="radau",mass=2,digits=75,atol="1e-24",rtol="1e-24",
    parameters=options(rate=0,drive=2),sensitivity=[drive;rate],
    tangent=1,tensor_outputs=1));
mpreal tol=mpreal("1e-23",75);
assert(flow.execution=="completed" && flow.sensitivity_count==2);
assert(flow.mass_real_coordinate_rank==1 && flow.has_tensor_sensitivity==1);
assert(abs(flow.values_tensor(2,1)-mpreal("13/4",75))<tol);
assert(abs(flow.sensitivity_tensor(2,1,1)-mpreal("1/8",75))<tol);
assert(abs(flow.sensitivity_tensor(2,1,2)-mpreal("25/64",75))<tol);
assert(abs(flow.tangent_tensor(2,1,1)-1)<tol);
mathdisplay(flow.sensitivity);

% Preserve physical and sensitivity arrays when a work limit stops the solver.
record partial=mpodesolve(model,3,[0;1;2],options(
    parameters=options(rate=2,drive=1),sensitivity=rate,digits=75,
    max_steps=1,atol="1e-24",rtol="1e-24",tensor_outputs=1));
assert(partial.outcome=="work_limit" && partial.has_tensor_sensitivity==1);
assert(partial.sensitivity_tensor(1,1,1)==0 && partial.values_tensor(1,1)==3);

% Uniformly tiny masses have the same conditioning as a scalar unit mass.
symbolic tiny_mass=symexact("1e-200");
symbolic_model tiny=symode(tiny_mass*rate,x,t);
record scaled=mpodesolve(tiny,0,symexactmatrix("[0;1/4]"),options(
    mass=tiny_mass,parameters=options(rate=2),sensitivity=rate,
    digits=75,atol="1e-24",rtol="1e-24",tensor_outputs=1));
assert(scaled.outcome=="reached_last_sample");
assert(abs(scaled.values_tensor(2,1)-mpreal("1/2",75))<tol);
assert(abs(scaled.sensitivity_tensor(2,1,1)-mpreal("1/4",75))<tol);
