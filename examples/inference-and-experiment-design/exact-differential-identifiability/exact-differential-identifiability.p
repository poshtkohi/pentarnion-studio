% Unknown initial condition and parameters in x' = a+b, with output x.
syms x a b real;
record study = sympoly("differential_identifiability",[a+b;x],x,
    options(parameters=[a;b],combinations=[a+b;a;x]));
assert(study.execution=="completed" && study.closure==1);
assert(study.generic_rank==2 && study.unknown_count==3 && study.parameter_rank==1);
assert(study.identified_parameters==0 && study.identified_combinations==2);
assert(study.ambiguous_combinations==1 && study.closure_reason=="lie_closed");
assert(symzero(study.value(2,1)-(a+b))=="proved");
display(study.parameter_statuses);
display(study.combination_statuses);

% At order zero, the individual parameters have not yet been analysed at all orders.
record limited = sympoly("differential_identifiability",[a+b;x],x,
    options(parameters=[a;b],max_order=0));
assert(limited.closure==0 && limited.outcome=="finite_jet_analysis_certified");

% The squared output is locally invertible away from x=0, with a global sign ambiguity.
record squared = sympoly("differential_identifiability",[symexact(0);x^2],x,
    options(combinations=x));
assert(squared.closure==1 && squared.generic_rank==1 && squared.identified_combinations==1);
assert(squared.regularity_conditions!="[]");
