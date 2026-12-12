% The two lines intersect at the origin, with different primary multiplicities.
syms x y real;
symbolic generator=-7*(x+y)^2*(x-y)^3;
record decomposition=sympoly("principal_primary",generator,[x;y]);
assert(decomposition.outcome=="decomposed" && decomposition.component_count==2);
assert(decomposition.is_radical==0);
assert(decomposition.verification=="exact_primary_intersection_checked");
assert(symzero(decomposition.generator_scale*decomposition.monic_generator-generator)=="proved");
assert(symzero(decomposition.radical_generator-(x+y)*(x-y))=="proved");
assert(symzero(decomposition.value(1,2)*decomposition.value(2,2)-decomposition.monic_generator)=="proved");
mathdisplay(decomposition.value);
mathdisplay(decomposition.multiplicities);

% The zero ideal is prime; a nonzero rational constant generates the unit ideal.
record zero=sympoly("principal_primary",0,[x;y]);
record whole=sympoly("principal_primary",2,[x;y]);
assert(zero.outcome=="zero_ideal" && zero.is_radical==1 && zero.component_count==1);
assert(whole.outcome=="unit_ideal" && whole.is_radical==1 && whole.component_count==0);
