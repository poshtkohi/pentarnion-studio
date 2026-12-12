% An implicit state has a moving and a stationary trajectory through this jet.
syms x v a y w b t real;
symbolic relation=x^2+x-v^2;
record cusp=sympoly("dae_analytic_lift",relation,[x,v],
    options(initial_jet=symexactmatrix("[0,0]")));
assert(cusp.outcome=="verified" && cusp.source_jet_rank==0);
assert(cusp.chart_method=="automatic_implicit_state_graph_with_removable_contact");
assert(cusp.stationary_alternative_verified==1);
mathdisplay(cusp.chart_rates);

% The exact second derivatives select the moving trajectory of a coupled model.
record coupled=sympoly("dae_analytic_lift",[relation;w-v],[x,v,a;y,w,b],
    options(initial_jet=symexactmatrix("[0,0,1/2;2,0,1/2]")));
assert(coupled.outcome=="verified" && coupled.stationary_alternative_verified==0);
assert(coupled.chart_method=="automatic_implicit_state_graph_with_removable_contact");
mathdisplay(coupled.value);

% A time-dependent implicit curve provides a different contact acceleration.
record clocked=sympoly("dae_analytic_lift",x^2+x-(1+t)*v^2,[x,v],
    options(time=t,time_initial=1,initial_jet=symexactmatrix("[0,0]")));
assert(clocked.outcome=="verified" && clocked.stationary_alternative_verified==1);
mathdisplay(clocked.chart_rates);
