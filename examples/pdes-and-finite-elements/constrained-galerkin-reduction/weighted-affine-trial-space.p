% Reduce a three-state model while keeping the third physical state fixed at one.
matrix system_a=[-2,2.0/3,.5;0,-5,0;0,0,0];
matrix input_b=[2;0;0];
matrix output_c=[1,0,2];
matrix trial_basis=[1;0;0];
matrix full_metric=[2,1,0;1,3,0;0,0,1];
matrix constraint_g=[0,0,1];
matrix origin=[2;0;1];
record reduced=galerkin_reduce(system_a,input_b,output_c,trial_basis,options(
    metric=full_metric,state_scales=[2;3;1],constraints=constraint_g,constraint_values=1,
    anchor=origin,forcing=[1.5;0;0]));
assert(reduced.closed_subspace==1 && reduced.constraint_error<1e-12);
assert(reduced.energy_identity_error<1e-12 && reduced.projection_error<1e-12);
assert(abs(reduced.project(1,2)-1.0/6)<1e-12);
assert(abs(reduced.forcing(1)+1)<1e-12 && abs(reduced.output_offset(1)-4)<1e-12);

% Compute the response directly from the original matrices at a nonzero real shift.
real shift=4;
matrix full_response=output_c*linsolve(shift*eye(3)-system_a,input_b);
matrix reduced_response=reduced.C*linsolve(shift*eye(1)-reduced.A,reduced.B);
assert(norm(full_response-reduced_response,"fro")<1e-12);
assert(abs(full_response(1)-1.0/3)<1e-12);

% A finite coordinate displacement still has the prescribed trace.
matrix state_at_three=reduced.anchor+3*reduced.lift;
assert(abs(state_at_three(3)-1)<1e-12);
display("Full and reduced responses",full_response,reduced_response);
display("Reduced metric and physical lift",reduced.metric,reduced.lift);
