% Two-state diffusion with two independent Brownian channels.
syms x y drift_coefficient real;
symbolic_matrix drift=symexact([0;0]);
symbolic_matrix diffusion_factor=[x,1;y,2];
symbolic_matrix coordinate_map=[x*y;x^2+y^2];
record transformed=sympoly("ito_transform",drift,[x;y],
    options(diffusion=diffusion_factor,map=coordinate_map));
assert(transformed.verification=="exact_ito_chain_rule_checked");
assert(transformed.source_state_count==2 && transformed.target_state_count==2 && transformed.noise_count==2);
assert(transformed.coefficient_coordinates=="source_state");
assert(symzero(transformed.drift(1)-x*y-2)=="proved");
assert(symzero(transformed.drift(2)-x^2-y^2-5)=="proved");
assert(symzero(transformed.diffusion(1,1)-2*x*y)=="proved");
assert(symzero(transformed.covariance(1,2)-(4*x*y*(x^2+y^2)+(y+2*x)*(2*x+4*y)))=="proved");
mathdisplay(transformed.drift);
mathdisplay(transformed.diffusion);
mathdisplay(transformed.covariance);

% A linear nonorthogonal projection has no Itô correction.
record linear=sympoly("ito_transform",[drift_coefficient*x;y],[x;y],
    options(diffusion=symexact([1;2]),map=x+2*y,parameters=drift_coefficient));
assert(symzero(linear.ito_correction(1))=="proved");
assert(symzero(linear.drift(1)-drift_coefficient*x-2*y)=="proved");
assert(symzero(linear.covariance(1,1)-25)=="proved");
