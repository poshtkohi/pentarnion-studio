syms x y real;
% Euclidean norm squared does not decrease in every direction for this stable system.
symbolic_matrix field=[x+2*y;-2*x-3*y];
record global_proof=sympoly("search_dynamics_sos",field,[x;y]);
assert(global_proof.outcome=="verified_global_asymptotic_stability" && global_proof.iterations_used>0);
mathdisplay(global_proof.value);
mathdisplay(global_proof.lie_derivative);
mathdisplay(global_proof.lyapunov_gram);

% Growth outside the ball does not invalidate the certified local trapping region.
record local_proof=sympoly("search_dynamics_sos",-x+x^3,x,
    options(radius="1/2",level="1/1000"));
assert(local_proof.outcome=="verified_trapping_sublevel");
assert(global_proof.periodic_exclusion=="global" && local_proof.periodic_exclusion=="certified_sublevel");
mathdisplay(local_proof.barrier);
mathdisplay(local_proof.ball_multiplier_gram);
