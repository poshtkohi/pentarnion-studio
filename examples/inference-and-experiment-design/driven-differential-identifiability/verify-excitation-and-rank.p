% A varying measured input distinguishes both unknown coefficients.
syms x a b drive drive_d1 drive_d2 clock real;
symbolic_matrix jets=[drive,drive_d1,drive_d2];
record excited=sympoly("differential_identifiability",[a+b*drive;x],x,
    options(parameters=[a;b],input_jets=jets));
assert(excited.closure==1 && excited.closure_reason=="full_rank");
assert(excited.input_count==1 && excited.input_jet_columns==3);
assert(excited.unknown_count==3 && excited.identified_parameters==2);
assert(symzero(excited.value(3,1)-b*drive_d1)=="proved");
display("Excitation conditions",excited.regularity_conditions);

% An input value and first derivative do not supply order two.
record limited=sympoly("differential_identifiability",[a+b*drive;x],x,
    options(parameters=[a;b],input_jets=[drive,drive_d1]));
assert(limited.closure==0 && limited.closure_reason=="input_jet_limit");
assert(limited.derivative_order==1 && limited.identified_parameters==0);

% Excitation cannot separate coefficients which always occur as a sum.
record pair=sympoly("differential_identifiability",[(a+b)*drive;x],x,
    options(parameters=[a;b],input_jets=jets,combinations=[a+b;a]));
assert(pair.closure==1 && pair.closure_reason=="lie_closed");
assert(pair.identified_parameters==0 && pair.identified_combinations==1);
assert(pair.ambiguous_combinations==1);
display(pair.combination_statuses);

% Time advances independently and does not add an unknown.
record timed=sympoly("differential_identifiability",[a;clock*x],x,
    options(parameters=a,time=clock));
assert(timed.has_explicit_clock==1 && timed.unknown_count==2 && timed.closure==1);
assert(symzero(timed.value(2,1)-x-clock*a)=="proved");
mathdisplay(timed.value);
