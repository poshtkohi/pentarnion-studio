% The complex mass 1+I maps the supplied forcing to z'=conj(z).
% Check the real-coordinate tangent without treating the field as holomorphic.
syms z complex;
syms t real;
symbolic phase=symexact("1+I");
symbolic_model model=symode(phase*conj(z),z,t);
record flow=mpcomplexodesolve(model,mpcomplex("1+2*I",75),symexactmatrix("[0;1/5]"),
    options(mass=mpcomplex("1+I",75),method="radau",digits=75,atol="1e-13",rtol="1e-13",
            tangent=1,tensor_outputs=1));
assert(flow.execution=="completed" && flow.mass_real_coordinate_rank==2);
mpreal tolerance=mpreal("2e-12",75);
mpcomplex expected=mpcomplex("exp(1/5)+2*I*exp(-1/5)",75);
assert(abs(flow.values_tensor(2,1)-expected)<tolerance);
assert(abs(flow.tangent_tensor(2,1,1)-exp(mpreal("1/5",75)))<tolerance);
assert(abs(flow.tangent_tensor(2,2,2)-exp(mpreal("-1/5",75)))<tolerance);
mathdisplay(flow.values_tensor(2,1));
