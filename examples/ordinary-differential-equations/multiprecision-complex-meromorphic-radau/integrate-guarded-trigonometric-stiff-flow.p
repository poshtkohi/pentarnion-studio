syms z offset velocity complex;
syms t real;
symbolic intended=offset+velocity*t;
symbolic rhs=velocity-1000*(z-intended)+tan(z)-tan(intended)+tanh(z)-tanh(intended)
    +sec(z)-sec(intended)+log10(z)-log10(intended);
symbolic_model model=symode(rhs,z,t);
mpcomplex initial=mpcomplex("1/4+I/5",85);
mpcomplex drift=mpcomplex("1/6+I/7",85);
symbolic_matrix times=symexactmatrix("[0;1/50]");
record flow=mpcomplexodesolve(model,initial,times,
    options(method="radau7",digits=85,atol="1e-48",rtol="0",max_steps=64,tensor_outputs=1,
            parameters=options(offset=initial,velocity=drift)));
assert(flow.execution=="completed" && flow.method=="radau_iia_7");
mpcomplex reference=mpcomplex("1/4+I/5+(1/6+I/7)/50",85);
assert(abs(flow.values_tensor(2,1)-reference)<mpreal("1e-46",85));
mathdisplay(flow.values_tensor(2,1));
