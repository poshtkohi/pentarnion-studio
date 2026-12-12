% State weights offset the derivative order in an exact normal form.
syms x v a y w b t real;
record ranked=sympoly("differential_normal_form",v-w,[x,v;y,w],
    options(query=w,ranking="weighted_orderly",ranking_weights=[0;3]));
assert(symzero(ranked.value(1)-v)=="proved");

% A coupled velocity determinant vanishes persistently on one branch.
% The first equation then forces x=0 while the second forces w=0.
record branches=sympoly("differential_characteristic_decompose",[v^2-x;w-v],[x,v;y,w]);
assert(branches.complete==1 && branches.component_count==2 && branches.singular_split_count==1);
mathdisplay(branches.value);

% This lower-rank system leaves one arbitrary top-jet rate.
record free_component=sympoly("differential_characteristic_decompose",w-v,[x,v;y,w]);
assert(free_component.complete==1 && free_component.free_rate_component_count==1);

% A rational contact chart, discovered from the coupled residuals, gives
% x=v^2, y=2*v^2 and v'=1/2 through the singular jet v=0.
symbolic_matrix coupled=[x-v^2;y-2*x;w-2*v];
record crossing=sympoly("dae_analytic_lift",coupled,[x,v,a;y,w,b],
    options(initial_jet=symexactmatrix("[0,0,1/2;0,0,1]")));
assert(crossing.outcome=="verified" && crossing.source_jet_singular==1);
assert(crossing.chart_method=="automatic_coupled_contact_chart");
assert(symzero(crossing.chart_rates(1)-symexact("1/2"))=="proved");
mathdisplay(crossing.value);

% A clocked second-order model recovers a regular phase chart.
record timed=sympoly("dae_analytic_lift",a+x-t,[x,v,a],
    options(initial_jet=symexact([0,0,1]),time=t,time_initial=1));
assert(timed.outcome=="verified" && timed.independent_coordinates==2);
