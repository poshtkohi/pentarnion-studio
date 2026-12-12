% Native stiff MPFR flow with one fast and one slow state.
syms x y t real;
symbolic_model model=symode([-1000000*(x-2);1+0*y],[x;y],t);
tensor<bigint,2> initial=tensor(bigint(3),[2]);
initial(2)=bigint("2^100");
tensor<rational,4> times=tensor(rational(0,1),[4]);
times(2)=rational(1,1000000);
times(3)=rational(1,10000);
times(4)=rational(1,1);
record flow=mpodesolve(model,initial,times,options(method="radau",digits=85,atol="1e-13",rtol="0",max_steps=256));
assert(flow.execution=="completed" && flow.method=="radau_iia_5");
assert(flow.has_tensor_values==1 && flow.has_error_estimate==1);
assert(abs(flow.values_tensor(2,1)-(2+exp(mpreal("-1",85))))<mpreal("4e-12",85));
assert(abs(flow.values_tensor(4,1)-2)<mpreal("1e-12",85));
assert(abs(flow.values_tensor(4,2)-mpreal("2^100+1",85))<mpreal("1e-48",85));
mathdisplay(flow.values_tensor(4,2)-flow.values_tensor(1,2));
