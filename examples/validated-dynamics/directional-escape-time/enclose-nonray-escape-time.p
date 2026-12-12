syms x y real;
symbolic_matrix chart_box=symexactmatrix("[0,1/2;0,1]");
record escape=sympoly("certify_directional_escape",[x*x+x*y;x*x],[x;y],options(box=chart_box,axis=1));
assert(escape.outcome=="finite_escape_time_enclosed" && escape.invariant_box_verified==1);
assert(symzero(escape.value(1,1)-symexact("1/4"))=="proved");
assert(symzero(escape.value(1,2)-symexact("1/2"))=="proved");
record travel=sympoly("certify_directional_escape",[x*x+x*y;x*x],[x;y],
    options(box=chart_box,axis=1,target_radius=symexact("1/4")));
assert(travel.outcome=="travel_time_enclosed" && symzero(travel.value(1,1)-symexact("1/8"))=="proved");
mathdisplay(escape.value);

% The weighted chart tracks y/x^2. Its radial clock stays regular at infinity.
symbolic_matrix weighted_box=symexactmatrix("[0,1/2;0,2]");
record weighted=sympoly("certify_directional_escape",[x*x;x*y+x*x*x],[x;y],
    options(box=weighted_box,weights=symexactmatrix("[1;2]")));
assert(weighted.outcome=="finite_escape_time_enclosed");
assert(symzero(weighted.value(1,1)-symexact("1/2"))=="proved");
assert(symzero(weighted.value(1,2)-symexact("1/2"))=="proved");
