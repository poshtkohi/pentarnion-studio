% u'(t) = u(t-1) with history u = 1 on [-1,0].
matrix constant_history=[1;1];
record delay_solution=ddesolve_linear(0,1,constant_history,options(delay=1,steps_per_delay=64,steps=320));
assert(delay_solution.status=="completed");
assert(abs(delay_solution.values(65,1)-2)<1e-12);
assert(abs(delay_solution.values(129,1)-3.5)<1e-12);
assert(abs(delay_solution.values(321,1)-19.175)<1e-8);
assert(delay_solution.initial_derivative_jump(1,1)==1);
assert(delay_solution.potential_breakpoints(6,1)==5);
display(delay_solution.values(321,1));

% A triangular history integrates exactly to 1 over the first delay interval.
matrix triangular_history=[0;2;0];
record knot_solution=ddesolve_linear(0,1,triangular_history,options(delay=1,steps_per_delay=16,steps=16));
assert(abs(knot_solution.values(17,1)-1)<1e-12);
assert(knot_solution.potential_breakpoints(2,1)==0.5);
assert(knot_solution.initial_derivative_jump(1,1)==4);
