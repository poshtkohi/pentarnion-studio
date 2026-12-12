% Compare one half-order nonlinear field in three coordinate descriptions.
algebra Cross=builtin_algebra("lie_so3");
algebra Sheared=import_algebra("sheared-cross-table.json");

native function element<Cross> cartesian_field(real t,element<Cross> p) {
    element<Cross> forcing=0.125*Cross.x-0.0625*Cross.y+0.09375*Cross.z;
    return forcing+0.25*(Cross.x*p)+0.125*((Cross.x*p)*p)-0.0625*(p*(Cross.y*p));
}
native function element<Sheared> sheared_field(real t,element<Sheared> p) {
    element<Sheared> forcing=0.15625*Sheared.a-0.0625*Sheared.b+0.046875*Sheared.c;
    element<Sheared> direction=Sheared.b-0.5*Sheared.a;
    return forcing+0.25*(Sheared.a*p)+0.125*((Sheared.a*p)*p)-0.0625*(p*(direction*p));
}
native function [real du,real dv,real dw] flattened_field(real t,real u,real v,real w) {
    return 0.125-0.125*(v*v+w*w)+0.0625*u*v,
        -0.0625-0.25*w+0.125*u*v-0.0625*(w*w+u*u),
        0.09375+0.25*v+0.125*u*w+0.0625*v*w;
}

% S maps sheared coordinate columns to Cartesian coordinates.
matrix S=[1,0.5,0;0,1,0;0,0,2];
matrix cartesian_metric=[1,0,0;0,1,0;0,0,1];
matrix sheared_metric=transpose(S)*cartesian_metric*S;
matrix initial_coordinates=[0.25;-0.125;0.1875];
matrix sheared_coordinates=[0.3125;-0.125;0.09375];
assert(norm(S*sheared_coordinates-initial_coordinates,"fro")==0);
element<Cross> p0=0.25*Cross.x-0.125*Cross.y+0.1875*Cross.z;
element<Sheared> q0=0.3125*Sheared.a-0.125*Sheared.b+0.09375*Sheared.c;

record cartesian=fdesolve(@cartesian_field,p0,options(alpha="1/2",t0=0,t1=1,
    steps=64,method="pece",atol=1e-9,rtol=1e-6,metric=cartesian_metric,refine=1));
record sheared=fdesolve(@sheared_field,q0,options(alpha="1/2",t0=0,t1=1,
    steps=64,method="pece",atol=1e-9,rtol=1e-6,metric=sheared_metric,refine=1));
record flattened=fdesolve(@flattened_field,initial_coordinates,options(alpha="1/2",t0=0,t1=1,
    steps=64,method="pece",atol=1e-9,rtol=1e-6,metric=cartesian_metric));
assert(cartesian.completed && sheared.completed && flattened.completed);
assert(cartesian.refinement_completed && sheared.refinement_completed);
assert(norm(cartesian.refinement_scaled-sheared.refinement_scaled,"fro")<2e-7);
assert(norm(cartesian.t-sheared.t,"fro")==0 && norm(cartesian.t-flattened.t,"fro")==0);

% Samples are rows, so convert them back with the transpose of S.
matrix reconstructed=sheared.values*transpose(S);
real basis_difference=norm(cartesian.values-reconstructed,"fro");
real flattening_difference=norm(cartesian.values-flattened.values,"fro");
assert(basis_difference<2e-11 && flattening_difference<2e-11);
assert(norm(cartesian.rhs_values-sheared.rhs_values*transpose(S),"fro")<2e-11);
assert(norm(cartesian.rhs_values-flattened.rhs_values,"fro")<2e-11);
display("Trajectory differences after basis conversion and flattening",basis_difference,flattening_difference);

figure(1);
subplot(1,2,1);
plot(cartesian.t,cartesian.values(:,1));hold("on");
plot(sheared.t,reconstructed(:,1));hold("off");
title("Cartesian x coordinate in both bases");xlabel("Time");
subplot(1,2,2);
plot(reconstructed(:,1),reconstructed(:,2));
title("Reconstructed xy trajectory");xlabel("x");ylabel("y");
