% Integrate x'=y and y'=0 over a clock interval lost in binary64.
syms x y t real;
symbolic_model shear_model=symode([y;0*x],[x;y],t);
tensor<bigint,2> initial=tensor(bigint(1),[2]);
initial(1)=bigint("2^100");
mpreal clock_origin=mpreal("1e30",120);
mpreal separation=mpreal("1e-12",120);
tensor<mpreal,2> sample_times=tensor(clock_origin,[2]);
sample_times(2)=clock_origin+separation;

record flow=mpodesolve(shear_model,initial,sample_times,options(tangent=1,atol="1e-47",rtol="1e-45"));
assert(flow.execution=="completed" && flow.digits==120);
assert(flow.has_tensor_values==1 && flow.has_tensor_tangent==1 && flow.has_tensor_growth_rates==1);
mpreal delta_t=flow.t_tensor(2)-flow.t_tensor(1);
mpreal delta_x=flow.values_tensor(2,1)-flow.values_tensor(1,1);
assert(delta_t>0 && abs(delta_t-separation)<mpreal("1e-85",120));
assert(abs(delta_x-delta_t)<mpreal("1e-85",120));
assert(flow.values_tensor(2,2)==1 && flow.tangent_tensor(2,1,1)==1);
assert(abs(flow.tangent_tensor(2,1,2)-delta_t)<mpreal("1e-85",120));
assert(flow.tangent_tensor(2,2,1)==0);
mathdisplay(delta_x);
mathdisplay(flow.tangent_tensor(2,1,2));
