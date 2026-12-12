% Analyze two copies with the same regular input trajectory.
syms x a b xr ar br u du w dw y y1 y2 real;
symbolic_matrix experiment=[a+b*u;x];
record varying=sympoly("trajectory_identifiability",experiment,x,
    options(parameters=[a;b],replica=[xr;ar;br],inputs=u,input_derivatives=du,
    input_residuals=(u+1)*(du-u),input_initial=1));
assert(varying.input_law_status=="implicit_full_column_rank_certified");
assert(varying.closure==1 && varying.identified_parameters==2);
assert(symzero(varying.input_regularity_guard-u-1)=="proved");
mathdisplay(varying.input_derivative_graph);

% The original residual loses rank at u=-1, even though the reduced law is u'=u.
record singular=sympoly("trajectory_identifiability",experiment,x,
    options(parameters=[a;b],replica=[xr;ar;br],inputs=u,input_derivatives=du,
    input_residuals=(u+1)*(du-u),input_initial=-1));
assert(singular.domain_status=="empty_admissible_domain");

% A chosen rational branch solves the nonlinear implicit law du^2=u^2 on u!=0.
record decay_branch=sympoly("trajectory_identifiability",experiment,x,
    options(parameters=[a;b],replica=[xr;ar;br],inputs=u,input_derivatives=du,
    input_residuals=du^2-u^2,input_branch=-u,input_initial=1));
assert(decay_branch.input_law_status=="implicit_rational_branch_certified");
assert(decay_branch.identified_parameters==2);
mathdisplay(decay_branch.input_derivative_graph);

% Differentiate the invariant input relation w=u^2 to determine its rate.
record relations=sympoly("constrained_output_eliminate",[w;x],x,
    options(inputs=[u;w],input_derivatives=[du;dw],input_residuals=du-u,
    input_constraints=w-u^2,jets=[y,y1,y2]));
assert(relations.input_law_equations==2 && relations.outcome=="elimination_ideal_verified");
record residual_check=sympoly("reduce",y2-2*u^2,[u;w;y;y1;y2],options(rhs=relations.value));
assert(symzero(residual_check.value)=="proved");
mathdisplay(relations.value);

% Retain an algebraic derivative as an extra known input coordinate.
syms v dv y3 real;
record lifted=sympoly("constrained_output_eliminate",[u;x],x,
    options(inputs=[u;v],input_derivatives=[du;dv],input_residuals=du-v,
    input_constraints=v^2-u,jets=[y,y1,y2,y3]));
assert(lifted.outcome=="elimination_ideal_verified" && lifted.input_law_equations==2);
record algebraic_check=sympoly("reduce",2*y3-1,[u;v;y;y1;y2;y3],options(rhs=lifted.value));
assert(symzero(algebraic_check.value)=="proved");
mathdisplay(lifted.value);
