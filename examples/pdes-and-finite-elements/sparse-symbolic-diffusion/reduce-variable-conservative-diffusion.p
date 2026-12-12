syms x real;
% Nonuniform grid with variable coefficients and a homogeneous Robin end.
record cells_model=pde_discretize(x,[0;1/4;1],options(storage=1+x,diffusion=1+x,
    reaction=x,source=1,left="neumann",right="robin",right_leakage=2));
assert(cells_model.cells==2);
assert(abs(cells_model.mass(1)-0.28125)<1e-14);
assert(abs(cells_model.conductance(1)-2.5)<1e-14);
assert(abs(cells_model.grounding(2)-0.46875-16/11)<1e-14);
record one_mode=pde_krylov_reduce(cells_model,[1;2],1,options(shift=3));
real edge=cells_model.conductance(1);
real first_diag=cells_model.grounding(1)+edge+3*cells_model.mass(1);
real last_diag=cells_model.grounding(2)+edge+3*cells_model.mass(2);
real transfer=(last_diag+4*edge+4*first_diag)/(first_diag*last_diag-edge*edge);
real projected=one_mode.input(1)^2/(one_mode.stiffness(1)+3*one_mode.mass(1));
assert(abs(transfer-projected)<1e-12);

% This model retains only flux factors for 1024 cells and keeps the Neumann mean.
record diffusion_model=pde_discretize(x,linspace(0,1,1025),
    options(diffusion=1+x^2,source=x,storage=1));
record reduction=pde_krylov_reduce(diffusion_model,diffusion_model.load,4,options(preserve_mean=1));
assert(reduction.cells==1024 && reduction.rank==4 && reduction.mean_preserved==1);
assert(reduction.stiffness(1,1)==0 && reduction.projection_error<1e-10);
display("Full cells and reduced rank",reduction.cells,reduction.rank);
display("Reduced dissipation form",reduction.stiffness);
