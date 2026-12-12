syms z frequency complex;
syms t real;
symbolic_model model=symode(frequency*z,z,t);
symbolic_matrix times=symexactmatrix("[0;1/1000]");
record flow=mpcomplexodesolve(model,mpcomplex("1+I",80),times,
    options(method="radau7",digits=80,atol="1e-16",rtol="0",max_steps=500,tensor_outputs=1,
            parameters=options(frequency=mpcomplex("-1000+250*I",80))));
assert(flow.execution=="completed" && flow.method=="radau_iia_7");
assert(flow.tangent_dimension==2);
mpcomplex reference=mpcomplex("(1+I)*exp(-1+I/4)",80);
mpcomplex actual=flow.values_tensor(2,1);
mpreal threshold=mpreal("1e-14",80);
assert(abs(realpart(actual)-realpart(reference))<threshold);
assert(abs(imagpart(actual)-imagpart(reference))<threshold);
mathdisplay(actual);
