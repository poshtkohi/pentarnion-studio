% A single constraint relates two velocities. The remaining rate is arbitrary.
syms x v a y w b real;
record shared=sympoly("differential_characteristic_decompose",w-v,[x,v;y,w]);
assert(shared.complete==1 && shared.free_rate_component_count==1);

% The nonlinear second-order consistency equation leaves b arbitrary.
symbolic_matrix system=[v-y*w;a-w^2-y*b];
record family=sympoly("differential_characteristic_decompose",system,[x,v,a;y,w,b]);
assert(family.complete==1 && family.free_rate_component_count==1);
display(family.components);

% Choose a matching analytic control through the prescribed jet.
record lifted=sympoly("dae_analytic_lift",system,[x,v,a;y,w,b],
    options(initial_jet=symexactmatrix("[0,2,7;1,2,3]")));
assert(lifted.outcome=="verified" && lifted.source_jet_rank==1 && lifted.free_chart_rate_count==1);
assert(lifted.chart_method=="automatic_free_rate_contact_chart");
assert(symzero(lifted.initial_jet(1,3)-7)=="proved");
assert(symzero(lifted.initial_jet(2,3)-3)=="proved");
mathdisplay(lifted.value);
