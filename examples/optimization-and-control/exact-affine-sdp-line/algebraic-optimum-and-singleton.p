syms s real;

% The non-diagonal pencil is PSD exactly at and above (sqrt(5)-1)/2.
symbolic_matrix pencil=[s,1;1,s+1];
record minimum=sympoly("affine_sdp_line",pencil,[s],options(bits=40));
assert(minimum.coverage_complete==1 && minimum.solution_status=="optimal");
assert(minimum.has_lower==1 && minimum.has_upper==0);
assert(minimum.has_optimal_interval==1);
mathdisplay(minimum.value);

record only_point=sympoly("affine_sdp_line",[s,0;0,-s],[s]);
assert(only_point.feasible_kind=="singleton" && only_point.solution_status=="optimal");

record reversed=sympoly("affine_sdp_line",pencil,[s],options(objective=-1));
assert(reversed.solution_status=="unbounded_below");
