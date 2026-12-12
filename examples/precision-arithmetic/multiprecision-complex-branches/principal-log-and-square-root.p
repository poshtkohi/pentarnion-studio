% Principal logarithmic flow with a known analytic complex tangent.
syms z w complex;
syms t real;
symbolic_model log_model=symode(z*log(z),z,t);
record logarithmic=mpcomplexodesolve(log_model,mpcomplex("I",80),symexactmatrix("[0;1/10]"),
    options(method="radau",digits=80,tangent=1,tensor_outputs=1,atol="1e-13",rtol="1e-13"));
assert(logarithmic.execution=="completed" && logarithmic.has_tensor_tangent==1);
mpcomplex expected=mpcomplex("exp(I*pi*exp(1/10)/2)",80);
mpcomplex derivative=mpcomplex("exp(1/10)*exp(I*pi*exp(1/10)/2)/I",80);
mpreal tolerance=mpreal("3e-12",80);
assert(abs(logarithmic.values_tensor(2,1)-expected)<tolerance);
assert(abs(logarithmic.tangent_tensor(2,1,1)-realpart(derivative))<tolerance);
assert(abs(logarithmic.tangent_tensor(2,2,1)-imagpart(derivative))<tolerance);

% z(t)=(2+i+t/2)^2 stays inside this square-root chart.
symbolic_model root_model=symode(sqrt(w),w,t);
record radical=mpcomplexodesolve(root_model,mpcomplex("3+4*I",85),symexactmatrix("[0;1/5]"),
    options(digits=85,tangent=1,tensor_outputs=1,atol="1e-26",rtol="1e-26"));
assert(radical.execution=="completed" && radical.has_tensor_tangent==1);
mpreal small_error=mpreal("2e-24",85);
assert(abs(radical.values_tensor(2,1)-mpcomplex("(2+I+1/10)^2",85))<small_error);
mpcomplex root_derivative=mpcomplex("(2+I+1/10)/(2+I)",85);
assert(abs(radical.tangent_tensor(2,1,1)-realpart(root_derivative))<small_error);
assert(abs(radical.tangent_tensor(2,2,1)-imagpart(root_derivative))<small_error);
mathdisplay(logarithmic.values_tensor(2,1));
mathdisplay(radical.values_tensor(2,1));
