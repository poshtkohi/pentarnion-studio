use_algebra("A_gamma",gamma=1);
% Two projections of a two-driver affine diffusion both have standard Brownian marginals.
record additive=sdesolve_ito_system([0;0],[1,0;1,1],[0;0],
    options(duration=1,fine_steps=16,paths=1024,seed=13,event_normals=[1,0;-1,1],event_levels=[1;1]));
assert(additive.coordinates==2 && additive.drivers==2);
assert(additive.paired_norm(2)<1e-14);
assert(abs(additive.bridge_summary(1,1)-0.3173105079)<0.07);
assert(additive.event_summary(1,3)<=additive.bridge_summary(1,1));
display("Grid hits and bridge probabilities",additive.event_summary,additive.bridge_summary);

% Diagonal diffusion fields commute. Automatic derivatives produce their Milstein correction.
native function [real dx,real dy] zero_pair(real time,real x,real y) {return 0.0,0.0;}
native function [real dx,real dy] noise_x(real time,real x,real y) {return 0.5*x,0.0;}
native function [real dx,real dy] noise_y(real time,real x,real y) {return 0.0,0.5*y;}
record refined=sdesolve_ito_system(@zero_pair,(@noise_x,@noise_y),[1;2],
    options(duration=1,fine_steps=16,paths=192,seed=21,method="milstein_commutative"));
assert(refined.paired_norm(1)>refined.paired_norm(2) && refined.paired_norm(2)>0);
assert(refined.paired_order_available==1 && refined.paired_order>0.5);
display("Paired terminal RMS differences",refined.paired_rms);

% A typed quaternion state uses the same callback calculus on four real coefficients.
algebra H=builtin_algebra("quaternion");
native function element<H> zero_h(real time,element<H> state) {return 0.0*state;}
native function element<H> spin_h(real time,element<H> state) {return 0.25*(H.i*state);}
element<H> initial_h=H.j;
record rotated=sdesolve_ito_system(@zero_h,@spin_h,initial_h,
    options(duration=0.25,fine_steps=8,paths=8,seed=9,method="milstein"));
assert(rotated.coordinates==4 && rotated.drivers==1 && rotated.state_kind=="declared_algebra");
element<H> terminal_h=rotated.terminal_algebra(1,1);
display("Sample quaternion terminal",terminal_h);

native function pentarnion zero_penta(real time,pentarnion state) {return 0.0*state;}
native function pentarnion noise_penta(real time,pentarnion state) {return i;}
pentarnion y_penta=1;
record penta_paths=sdesolve_ito_system(@zero_penta,@noise_penta,y_penta,
    options(duration=1,fine_steps=8,paths=3,seed=12));
assert(penta_paths.coordinates==5 && penta_paths.state_kind=="pentarnion");
assert(penta_paths.terminal_fine(1,1)==1);
assert(abs(penta_paths.terminal_fine(1,2)-penta_paths.brownian_terminal(1,1))<1e-14);
pentarnion penta_terminal=penta_paths.terminal_algebra(1,1);
display("Sample Pentarnion terminal",penta_terminal);
