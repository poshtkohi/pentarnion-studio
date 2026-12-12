% Complex conjugation dynamics and its interleaved real tangent.
syms z complex;
syms t real;
symbolic_model model=symode(conj(z),z,t);
tensor<mpcomplex,1> initial=tensor(mpcomplex("1+2*I",85),[1]);
tensor<rational,2> times=tensor(rational(0,1),[2]);
times(2)=rational(1,5);
record flow=mpcomplexodesolve(model,initial,times,options(tangent=1,atol="1e-27",rtol="1e-27"));
assert(flow.execution=="completed" && flow.tangent_dimension==2);
assert(flow.has_tensor_values==1 && flow.has_tensor_tangent==1);
mpreal threshold=mpreal("5e-26",85);
mpcomplex value=flow.values_tensor(2,1);
assert(abs(realpart(value)-exp(mpreal("1/5",85)))<threshold);
assert(abs(imagpart(value)-2*exp(mpreal("-1/5",85)))<threshold);
assert(abs(flow.tangent_tensor(2,1,1)-exp(mpreal("1/5",85)))<threshold);
assert(abs(flow.tangent_tensor(2,2,2)-exp(mpreal("-1/5",85)))<threshold);
assert(flow.tangent_tensor(2,1,2)==0 && flow.tangent_tensor(2,2,1)==0);
mathdisplay(value);
