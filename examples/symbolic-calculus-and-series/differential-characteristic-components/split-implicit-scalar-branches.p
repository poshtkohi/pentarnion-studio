% The persistent zero-velocity branch and the moving branch are both found.
syms x v a t real;
record both=sympoly("differential_characteristic_decompose",v^2-4*x,[x;v;a]);
assert(both.complete==1 && both.component_count==2);
assert(both.singular_split_count==1 && both.unresolved_count==0);
mathdisplay(both.value);

% Acceleration two retains the moving branch and excludes the stationary branch.
record moving=sympoly("differential_characteristic_decompose",[v^2-4*x;a-2],[x;v;a]);
assert(moving.complete==1 && moving.component_count==1);
mathdisplay(moving.value);

% Acceleration three is incompatible on both differential branches.
record impossible=sympoly("differential_characteristic_decompose",[v^2-4*x;a-3],[x;v;a]);
assert(impossible.complete==1 && impossible.outcome=="no_admissible_branch");

% The clock derivative is one.
record timed=sympoly("differential_characteristic_decompose",[x-t^2;v-2*t],[x;v],options(time=t));
assert(timed.complete==1 && timed.component_count==1);

% Exhaustion is distinct from an empty component.
record limited=sympoly("differential_characteristic_decompose",v^2-4*x,[x;v;a],options(max_charts=1));
assert(limited.complete==0 && limited.unresolved_count==1);

% Verify an entire radical on three polynomial maps, including a nonreduced seed.
syms u y z s real;
symbolic_matrix zero_field=symexact([0;0;0]);
symbolic_matrix thickened=[u^2-y;y^2-u^2];
symbolic_matrix maps=[0,0,s;1,1,s;-1,1,s];
record mapped=sympoly("differential_decompose",zero_field,[u;y;z],
    options(constraints=thickened,parameter_maps=maps,map_parameters=s,nonzero=z-1));
assert(mapped.complete==1 && mapped.component_count==3);

% The missing negative component makes a proposed two-map cover fail.
symbolic_matrix short_map=[0,0,s;1,1,s];
record missing=sympoly("differential_decompose",zero_field,[u;y;z],
    options(constraints=thickened,parameter_maps=short_map,map_parameters=s));
assert(missing.complete==0 && missing.unresolved_count==1);
