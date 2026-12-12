syms x y s real;
symbolic reciprocal=s^2+(1-s)^2;
symbolic_matrix loop_path=[2*s*(1-s)/reciprocal;
    2*s*(1-s)*((1-s)^2-s^2)/reciprocal^2];
record loop=sympoly("verify_rational_connection",[y;x-2*x^3],[x;y],
    options(parameter=s,path=loop_path,rate=1));
assert(loop.connection_type=="homoclinic" && loop.path_identity_verified==1);
assert(loop.start_planar_saddle==1 && loop.end_planar_saddle==1);
mathdisplay(loop.value);

record front=sympoly("verify_rational_connection",x*(1-x),x,options(parameter=s,path=s));
assert(front.connection_type=="heteroclinic" && front.endpoint_equilibria_verified==1);
assert(evalf(front.value(1,1))==0 && evalf(front.value(1,2))==1);
mathdisplay(front.value);

record wrong=sympoly("verify_rational_connection",[y;x-2*x^3],[x;y],
    options(parameter=s,path=loop_path,rate=2));
assert(wrong.outcome=="flow_identity_failed");