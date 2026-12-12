syms state x_left x_right t_left t_right real;
symbolic field=-3*state^2;
symbolic residual=x_left^2+x_right+t_right-t_left-10;
record scaled=sympoly("nondimensional_ode",field,state,
    options(state_scales=symexact("2"),time_scale="1/6",
        boundary_left=x_left,boundary_right=x_right,
        boundary_clock=[t_left;t_right],boundary_times=symexactmatrix("[1;3]"),
        boundary_residuals=residual));
assert(scaled.has_value==1 && scaled.boundary_evidence=="exact_endpoint_inverse_checked");
assert(symzero(scaled.value(1)+state^2)=="proved");
assert(symzero(scaled.boundary_residuals(1)-(4*x_left^2+2*x_right+(t_right-t_left)/6-10))=="proved");
assert(symzero(scaled.boundary_times(1)-6)=="proved");
assert(symzero(scaled.boundary_times(2)-18)=="proved");
mathdisplay(scaled.boundary_residuals);
mathdisplay(scaled.boundary_times);
