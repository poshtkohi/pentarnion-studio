use_algebra("A_gamma",gamma=1);
syms t s x y z w real;
p = s+x*i+y*j+z*k+w*ell;
square_flow = symode(p*p,[s;x;y;z;w],t);
chart = symcoords(square_flow,"hyperspherical5");
polar_flow = symtransform(square_flow,chart);

record solver = options(t0=0,t1=0.15,sample_step=0.01,rtol=1e-10,atol=1e-12);
matrix q0 = [0.2,0.9,1.2,1.0,0.5];
matrix x0 = symmap(chart,options(r=q0(1),theta1=q0(2),theta2=q0(3),theta3=q0(4),phi=q0(5)));
record direct = symsolve(square_flow,x0,solver);
record polar = symsolve(polar_flow,q0,solver);
matrix q_end = polar.values(end,:);
matrix x_end = symmap(chart,options(r=q_end(1),theta1=q_end(2),theta2=q_end(3),theta3=q_end(4),phi=q_end(5)));
matrix comparison = max(abs(x_end-direct.values(end,:)'));
real discrepancy = comparison(1);
assert(discrepancy<1e-7);
display("Final direct/reconstructed maximum error",discrepancy);
