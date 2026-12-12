syms z gain complex;
syms t real;
symbolic_model model=symode(conj(gain)*z,z,t);
record flow=mpcomplexodesolve(model,mpcomplex("1+2*I",75),symexactmatrix("[0;1/4]"),options(
    parameters=options(gain=mpcomplex("0",75)),sensitivity=gain,
    atol="1e-24",rtol="1e-24",tensor_outputs=1));
mpreal tol=mpreal("1e-23",75);
assert(flow.execution=="completed" && flow.sensitivity_count==1 && flow.tangent_dimension==2);
assert(flow.has_tensor_tangent==0 && flow.has_tensor_sensitivity==1);
assert(abs(flow.sensitivity_tensor(2,1,1)-mpreal("1/4",75))<tol);
assert(abs(flow.sensitivity_tensor(2,2,1)-mpreal("1/2",75))<tol);
mathdisplay(flow.sensitivity);

% A real parameter remains real under the complex lowering, including its log guard.
syms positive_gain real;
symbolic_model guarded=symode(log(positive_gain)*z,z,t);
record real_direction=mpcomplexodesolve(guarded,mpcomplex("1+2*I",75),symexactmatrix("[0;1/4]"),options(
    parameters=options(positive_gain=1),sensitivity=positive_gain,
    atol="1e-24",rtol="1e-24",tensor_outputs=1));
assert(real_direction.outcome=="reached_last_sample");
assert(abs(real_direction.sensitivity_tensor(2,1,1)-mpreal("1/4",75))<tol);
assert(abs(real_direction.sensitivity_tensor(2,2,1)-mpreal("1/2",75))<tol);
