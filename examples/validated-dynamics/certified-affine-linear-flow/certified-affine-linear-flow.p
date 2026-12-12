% Certify all affine trajectories in an initial box over a time interval.
symbolic_matrix A=symexactmatrix("[0,1;0,0]");
symbolic_matrix initial_box=symexactmatrix("[0,1;2,3]");
symbolic_matrix forcing=symexactmatrix("[1;0]");
symbolic_matrix times=symexactmatrix("[1;2]");
record flow=symadvanced("certify_linear_flow",A,options(initial=initial_box,time=times,forcing=forcing,bits=192));
assert(flow.evidence=="interval_certified" && flow.state_count==2);
assert(symtruth(sympredicate("le",flow.value(1,1)-3))=="true");
assert(symtruth(sympredicate("ge",flow.value(1,2)-9))=="true");
assert(symtruth(sympredicate("le",flow.value(2,1)-2))=="true");
assert(symtruth(sympredicate("ge",flow.value(2,2)-3))=="true");
mathdisplay(flow.value);
