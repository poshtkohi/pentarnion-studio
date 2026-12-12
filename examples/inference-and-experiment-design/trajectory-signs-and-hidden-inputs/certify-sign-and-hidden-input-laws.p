% If a can have either sign, pairs with the same squared rate are ambiguous.
syms x a xr ar real;
symbolic_matrix model=[a^2;x];
record found=sympoly("trajectory_identifiability",model,x,
    options(parameters=a,replica=[xr;ar],witness_search=128));
assert(found.closure==1 && found.ambiguous_parameters==1 && found.witness_trials>0);
display(found.parameter_statuses);

% Both parameter copies are strictly positive. The unequal branch is impossible.
record positive_rate=sympoly("trajectory_identifiability",model,x,
    options(parameters=a,replica=[xr;ar],initial_positive=a));
assert(positive_rate.identified_parameters==1 && positive_rate.ambiguous_parameters==0);

% Differentiate two hidden constraints to make the known three-coordinate input explicit.
syms u w v du dw dv y y1 real;
record hidden=sympoly("constrained_output_eliminate",[v;x],x,
    options(inputs=[u;w;v],input_derivatives=[du;dw;dv],
    input_residuals=[du-w;dw-v],input_constraints=u,input_index_depth=2,jets=[y,y1]));
assert(hidden.outcome=="elimination_ideal_verified" && hidden.input_prolongation_rounds==2);
assert(hidden.input_invariants==3);
assert(symzero(hidden.input_derivative_graph(3))=="proved");
mathdisplay(hidden.value);
