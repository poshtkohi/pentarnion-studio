% A singular source Jacobian can have an analytic crossing trajectory.
syms x v q w real;
record crossing=sympoly("dae_analytic_lift",v^2-x,[x,v],options(initial_jet=symexact([0,0])));
assert(crossing.outcome=="verified" && crossing.source_jet_singular==1);
assert(crossing.chart_method=="automatic_state_graph_with_removable_pivot");
assert(symzero(crossing.chart_rates(1)-symexact("1/2"))=="proved");
assert(symzero(crossing.value(1,1)-v^2)=="proved");
mathdisplay(crossing.value);

% Source residuals have squared multiplicities and involve a second derivative.
% The independent chart coordinate q evolves at rate w, where w^2=q+1.
syms a u y b real;
symbolic_matrix source_jets=[x,u,a;y,v,b];
symbolic_matrix residuals=[(u-y)^2;(y^2-x-1)^2;(a-v)^2];
record lifted=sympoly("dae_analytic_lift",residuals,source_jets,
  options(chart=[q;w],initial=symexact([0;1]),rates=w,embedding=[q;w],constraints=w^2-q-1));
assert(lifted.outcome=="verified" && lifted.jet_order==2 && lifted.source_jet_rank==0);
assert(lifted.algebraic_coordinates==1 && lifted.unique_in_chart==1);
assert(symzero(lifted.determinant_at_anchor-2)=="proved");
assert(symzero(lifted.initial_jet(1,3)-symexact("1/2"))=="proved");
assert(symzero(lifted.initial_jet(2,3))=="proved");
mathdisplay(lifted.value);

% The exact nonzero chart determinant admits local membership by localization.
record local=sympoly("dae_analytic_lift",x,[x,v],options(chart=[q;w],initial=symexact([0;0]),
  rates=1,embedding=w-q,constraints=(w-q)*(q+1)));
assert(local.outcome=="verified");

% An invalid implicit-function premise must never produce a certificate.
record bad=sympoly("dae_analytic_lift",v^2-x,[x,v],options(chart=[q;w],initial=symexact([0;0]),
  rates=1,embedding=q,constraints=w*w-q));
assert(bad.outcome=="chart_jacobian_singular" && bad.has_value==0);
