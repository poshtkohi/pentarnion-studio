syms x y t real;
% The monic triangular tower has generic degree 37*43 over t.
record tower=sympoly("regular_chains",[x^37-t^41;y^43-t^47],[x;y;t]);
assert(tower.complete==1 && tower.chain_count==1 && tower.unresolved_count==0);
mathdisplay(tower.value);

% A nonconstant initial can be regular even without a constant leading coefficient.
record chart=sympoly("regular_chains",x*y-1,[x;y]);
assert(chart.complete==1 && chart.chain_count==1);
symbolic_matrix chart_initial=chart.initials;
assert(symzero(chart_initial(1,2)-y)=="proved");

record axes=sympoly("regular_chains",x*y,[x;y]);
assert(axes.complete==1 && axes.chain_count==2 && axes.split_attempts==1);
mathdisplay(axes.saturated_ideals);

record thick_point=sympoly("regular_chains",[x^2;x*y;y^2],[x;y]);
assert(thick_point.complete==1 && thick_point.chain_count==2 && thick_point.unresolved_count==0);
mathdisplay(thick_point.saturated_ideals);
