% Manufactured complex stiff flow with a clock-dependent mass and branch-safe forcing.
syms z z0 complex;
syms t real;
symbolic phase=symexact("1+I");
symbolic mass=1+phase*t;
symbolic path=z0+t/8;
symbolic reduced=1/8-700*(z-path)+asin(z)-asin(path)+asinh(z)-asinh(path);
symbolic_model complex_model=symode(mass*reduced,z,t);
mpcomplex initial=mpcomplex("1/4+I/3",85);
record complex_flow=mpcomplexodesolve(complex_model,initial,symexactmatrix("[0;1/50]"),
    options(method="radau7",digits=85,mass=mass,atol="1e-42",rtol="0",max_steps=64,
            tensor_outputs=1,parameters=options(z0=initial)));
assert(complex_flow.execution=="completed" && complex_flow.mass_matrix_kind=="time_dependent_nonsingular");
assert(abs(complex_flow.values_tensor(2,1)-mpcomplex("1/4+I/3+1/400",85))<mpreal("1e-40",85));
mathdisplay(complex_flow.values_tensor(2,1));

% With fixed clock mass, the derivative with respect to drive is 1-exp(-500*t).
syms y s drive real;
symbolic real_mass=(1+s)^2;
symbolic_model real_model=symode(real_mass*(-500*(y-drive)+1),y,s);
record real_flow=mpodesolve(real_model,3,symexactmatrix("[0;1/250]"),
    options(method="radau7",digits=85,mass=real_mass,atol="1e-15",rtol="1e-15",
            max_steps=300,parameters=options(drive=2),sensitivity=drive,tangent=1,tensor_outputs=1));
assert(real_flow.execution=="completed" && real_flow.mass_matrix_kind=="time_dependent_nonsingular");
mpreal exact_tangent=exp(mpreal("-2",85));
mpreal tolerance=mpreal("2e-13",85);
assert(abs(real_flow.tangent_tensor(2,1,1)-exact_tangent)<tolerance);
assert(abs(real_flow.sensitivity_tensor(2,1,1)-(1-exact_tangent))<tolerance);
mathdisplay(real_flow.sensitivity);
