% A squared cubic has vanishing raw rate Jacobian at this exact anchor.
syms x v a y w real;
symbolic F=v^3+v-x^2-1;
symbolic G=v^3+v-2*x^2;
record repeated=sympoly("dae_analytic_lift",F^2,[x,v],
    options(initial_jet=symexactmatrix("[1,1]")));
assert(repeated.outcome=="verified" && repeated.source_jet_rank==0);
assert(repeated.regularized_branch_count==1);

% The product has two local analytic rate laws through the same position and velocity.
record crossing=sympoly("dae_analytic_lift",F*G,[x,v],
    options(initial_jet=symexactmatrix("[1,1]")));
assert(crossing.outcome=="verified" && crossing.regularized_branch_count==2);

% Prescribing the acceleration makes only one of those local laws consistent.
record selected=sympoly("dae_analytic_lift",F*G,[x,v,a],
    options(initial_jet=symexactmatrix("[1,1,1]")));
assert(selected.outcome=="verified" && selected.regularized_branch_count==1);
mathdisplay(selected.value);

% The constraint F^2=0 only becomes explicit after combining the source equations.
symbolic H=w^3+w-y^2-1;
record coupled=sympoly("dae_analytic_lift",[H+F^2;H-F^2],[x,v;y,w],
    options(initial_jet=symexactmatrix("[1,1;1,1]")));
assert(coupled.outcome=="verified" && coupled.source_jet_rank==1);
assert(coupled.regularized_branch_count==1 && coupled.algebraic_coordinates==2);

% No branch admits this exact acceleration.
record impossible=sympoly("dae_analytic_lift",F*G,[x,v,a],
    options(initial_jet=symexactmatrix("[1,1,2]")));
assert(impossible.outcome=="initial_jet_mismatch");
