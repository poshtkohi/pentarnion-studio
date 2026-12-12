% Native Jacobi elliptic functions
% Run All to verify argument derivatives at fixed parameter m, check the squared identities numerically, and evaluate the trigonometric and hyperbolic endpoint cases. The native symbolic module is sufficient for these calculations.
syms u real;
symbolic sn_half = jacobisn(u,1/2);
symbolic cn_half = jacobicn(u,1/2);
symbolic dn_half = jacobidn(u,1/2);

% Exact argument derivatives
% The three equalities use the real argument u and fixed parameter m = 1/2.
symbolic derivative_sn = symdiff(sn_half,u);
symbolic derivative_cn = symdiff(cn_half,u);
symbolic derivative_dn = symdiff(dn_half,u);
assert(symzero(derivative_sn-cn_half*dn_half)=="proved");
assert(symzero(derivative_cn+sn_half*dn_half)=="proved");
assert(symzero(derivative_dn+sn_half*cn_half/2)=="proved");
mathdisplay(derivative_sn);
mathdisplay(derivative_cn);
mathdisplay(derivative_dn);

% Real numerical checks
% Evaluate sn, cn and dn at u = 0.7. Compare the limiting cases m = 0 and m = 1 with the elementary functions.
real probe_u = 0.7;
real sn_sample = symnumeric(sn_half,options(u=probe_u));
real cn_sample = symnumeric(cn_half,options(u=probe_u));
real dn_sample = symnumeric(dn_half,options(u=probe_u));
assert(abs(sn_sample^2+cn_sample^2-1)<1e-14);
assert(abs(dn_sample^2+sn_sample^2/2-1)<1e-14);
assert(abs(jacobisn(probe_u,0)-sin(probe_u))<1e-14);
assert(abs(jacobicn(probe_u,0)-cos(probe_u))<1e-14);
assert(jacobidn(probe_u,0)==1);
assert(abs(jacobisn(probe_u,1)-tanh(probe_u))<1e-14);
assert(abs(jacobicn(probe_u,1)-1/cosh(probe_u))<1e-14);
assert(abs(jacobidn(probe_u,1)-1/cosh(probe_u))<1e-14);
display("At u=0.7, m=1/2: ",sn_sample,cn_sample,dn_sample);

% Jacobi curves at m = 1/2
% Sample all three symbolic functions together and plot them against the real argument over [−4, 4].
symbolic_matrix jacobi_family = [sn_half;cn_half;dn_half];
vector arguments_u = linspace(-4,4,81);
matrix curve_values = zeros(81,3);
for(row_ix=1:81) {
    matrix triplet = symnumeric(jacobi_family,options(u=arguments_u(row_ix)));
    curve_values(row_ix,1) = triplet(1);
    curve_values(row_ix,2) = triplet(2);
    curve_values(row_ix,3) = triplet(3);
}
figure(1,"Name","Jacobi elliptic functions, parameter m = 1/2");
subplot(3,1,1); plot(arguments_u,curve_values(:,1)); ylabel("sn(u)");
subplot(3,1,2); plot(arguments_u,curve_values(:,2)); ylabel("cn(u)");
subplot(3,1,3); plot(arguments_u,curve_values(:,3)); ylabel("dn(u)"); xlabel("u");
