% Distinct positive quartic parameters cannot produce the same analytic trajectory.
syms x a xr ar real;
symbolic_matrix model=[a^4;x];
record identified=sympoly("trajectory_identifiability",model,x,
    options(parameters=a,replica=[xr;ar],initial_positive=a,real_projection=1));
assert(identified.outcome=="global_identification_verified" && identified.identified_parameters==1);
display(identified.parameter_statuses);

% Independent nonlinear rank-two blocks synthesize a rank-four Poisson tensor.
syms y z w real;
symbolic_matrix nonlinear_field=[x*y;0;z*w;0];
symbolic_matrix block_labels=symexact([1;1;2;2]);
record synthesis=sympoly("poisson_synthesize",nonlinear_field,[x;y;z;w],
    options(blocks=block_labels,hamiltonian_degree=1,frame_degree=0));
assert(synthesis.synthesis_status=="verified" && synthesis.generic_rank==4);
assert(synthesis.block_count==2 && synthesis.hamiltonian_status=="matched");
assert(symzero(synthesis.value(1,3))=="proved");
mathdisplay(synthesis.hamiltonian);
