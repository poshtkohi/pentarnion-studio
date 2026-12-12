syms x t real;
symbolic_model model=symode(-1000*(x-2),x,t);
symbolic_matrix times=symexactmatrix("[0;1/1000;1/50]");
record flow=mpodesolve(model,3,times,
    options(method="radau7",digits=80,atol="1e-16",rtol="0",max_steps=650,tangent=1,tensor_outputs=1));
assert(flow.execution=="completed" && flow.method=="radau_iia_7");
mpreal threshold=mpreal("1e-14",80);
mpreal transient=exp(mpreal("-1",80));
assert(abs(flow.values_tensor(2,1)-(2+transient))<threshold);
assert(abs(flow.tangent_tensor(2,1,1)-transient)<threshold);
assert(abs(flow.values_tensor(3,1)-(2+exp(mpreal("-20",80))))<threshold);
mathdisplay(flow.values);
