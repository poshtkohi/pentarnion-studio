R"PENTA(
native function real transport(real t, real x, real n, real u, real velocity) {
    return n*velocity*u;
}
matrix faces = [0,.25,.5,.75,1];
record first_order = pdeflux(transport,faces,[1,2,3,4],
    options(times=[0,.125],speed=1,cfl=.5,order=1,parameters=options(velocity=1)));
matrix first_history = first_order.fields.u.coefficients;
assert(norm(first_history(2,:)-[2.5,1.5,2.5,3.5],"fro")<1e-13);
assert(first_order.steps==1 && first_order.flux_evaluations==8);
assert(abs(first_order.fields.u.initial_integral(1)-2.5)<1e-13);
assert(abs(first_order.fields.u.conservation_drift(1))<1e-13);

algebra C = builtin_algebra("clifford",options(p=2,q=0));
native function [element<C> q_flux,real u_flux] coupled(real t, real x, real n, element<C> q, real u) {
    return n*(C.e1*q),n*u;
}
record second_order = pdeflux(coupled,faces,options(u=[1,2,3,4],q=[1,2,3,4]*C.e2),
    options(times=[0,.05,.1],speed=1,cfl=.4,order=2));
matrix q_history = second_order.fields.q.coefficients;
assert(size(q_history,2)==16 && abs(second_order.t(2)-.05)<1e-15);
assert(norm(q_history(1,3:4:16)-[1,2,3,4],"fro")<1e-13);
assert(norm(q_history(3,4:4:16),"fro")>.2);
assert(second_order.fields.q.basis_labels=="one,e1,e2,e12");
assert(norm(second_order.fields.q.conservation_drift,"fro")<1e-13);
display("PORTABLE_CONSERVATIVE_PDE_PASS");
)PENTA"
