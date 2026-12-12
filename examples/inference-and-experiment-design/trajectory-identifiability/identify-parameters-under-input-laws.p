% Unknown coefficients depend on what the known input actually does.
syms x a b xr ar br u y y1 y2 real;
symbolic_matrix experiment=[a+b*u;x];

% With u'=u and u(0)=1, the varying input separates a and b globally.
record varying=sympoly("trajectory_identifiability",experiment,x,
    options(parameters=[a;b],replica=[xr;ar;br],inputs=u,input_law=u,
    input_initial=1));
assert(varying.closure==1 && varying.identified_parameters==2);
assert(varying.outcome=="global_identification_verified");
mathdisplay(varying.value);

% With the same differential law, u(0)=0 gives the identically zero input.
% These two distinct b values generate the same complete output trajectory.
record quiet=sympoly("trajectory_identifiability",experiment,x,
    options(parameters=[a;b],replica=[xr;ar;br],inputs=u,input_law=u,
    input_initial=0,witness=symexact([0,2,1,0;0,2,3,0])));
assert(quiet.identified_parameters==1 && quiet.ambiguous_parameters==1);
assert(quiet.witness_status=="verified_trajectory_pair");
display(quiet.parameter_statuses);

% Recover a symbolic input/output relation without imposing an input initial.
record elimination=sympoly("constrained_output_eliminate",experiment,x,
    options(parameters=[a;b],inputs=u,input_law=u,jets=[y,y1,y2]));
assert(elimination.outcome=="elimination_ideal_verified");
record check=sympoly("reduce",y1-y2-a,[a;b;u;y;y1;y2],
    options(rhs=elimination.value));
assert(symzero(check.value)=="proved");
mathdisplay(elimination.value);

% A locally recoverable parameter can still have a global sign ambiguity.
record squared=sympoly("trajectory_identifiability",[a^2;x],x,
    options(parameters=a,replica=[xr;ar],witness=symexact([0,2;0,-2])));
assert(squared.closure==1 && squared.ambiguous_parameters==1);
display(squared.parameter_statuses);

