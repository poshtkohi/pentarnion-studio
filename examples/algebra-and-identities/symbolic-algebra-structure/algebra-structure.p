use_algebra("A_gamma", gamma=1);

% Exact derivations, commutant and centre.

algebra H = builtin_algebra("quaternion");
algebra L = builtin_algebra("lie_so3");
algebra J = builtin_algebra("jordan_sym2");
record h_derivations = symstructure("derivations", H);
record l_derivations = symstructure("derivations", L);
record j_commutant = symstructure("commutant", J);
record j_centre = symstructure("centre", J);
assert(h_derivations.execution == "completed");
assert(h_derivations.verification == "algebraic_certificate_verified");
assert(l_derivations.verification == "algebraic_certificate_verified");
matrix h_basis = symnumeric(h_derivations.value);
matrix l_basis = symnumeric(l_derivations.value);
assert(size(h_basis,1) == 16 && size(h_basis,2) == 3);
assert(size(l_basis,1) == 9 && size(l_basis,2) == 3);
assert(size(symnumeric(j_commutant.value),2) == 3);
assert(size(symnumeric(j_centre.value),2) == 1);
mathdisplay(j_centre);

% Exact polynomial locus equations and an automorphism candidate.

algebra D = builtin_algebra("dual");
element<D> dual_point;
record singular_dual = symstructure("singular_left_equation", D, dual_point);
symbolic_matrix singular_value = singular_dual.value;
dual_coordinates = symcomponents(dual_point);
at_unit = symcompose(singular_value, dual_coordinates, symexact([1;0]));
at_infinitesimal = symcompose(singular_value, dual_coordinates, symexact([0;1]));
assert(symzero(at_unit(1)-1) == "proved");
assert(symzero(at_infinitesimal(1)) == "proved");
record left_kernel_basis = symstructure("left_kernel", D, D.eps);
assert(size(symnumeric(left_kernel_basis.value),2) == 1);
element<H> quaternion_point;
record idempotent_formula = symstructure("idempotent_equations", H, quaternion_point);
unit_residual = symcompose(idempotent_formula.value, symcomponents(quaternion_point), symexact([1;0;0;0]));
assert(symzero(unit_residual(1)) == "proved" && symzero(unit_residual(2)) == "proved");
assert(symzero(unit_residual(3)) == "proved" && symzero(unit_residual(4)) == "proved");
record inner_map = symstructure("verify_automorphism", H,
    symexact([1,0,0,0;0,-1,0,0;0,0,-1,0;0,0,0,1]));
assert(inner_map.verification == "exact_residual_verified");
mathdisplay(singular_dual);

% The Fréchet derivative depends on multiplication grouping.

pentarnion p;
pent_coordinates = symcomponents(p);
k_direction = symexact([0;0;0;1;0]);
j_point = symexact([0;0;1;0;0]);
deriv_outer = symfrechet(i*(p*p), pent_coordinates, k_direction);
deriv_inner = symfrechet((i*p)*p, pent_coordinates, k_direction);
outer_at_j = symcompose(symcomponents(deriv_outer), pent_coordinates, j_point);
inner_at_j = symcompose(symcomponents(deriv_inner), pent_coordinates, j_point);
assert(symzero(outer_at_j(3)) == "proved");
assert(symzero(inner_at_j(3)-symexact(1/2)) == "proved");
assert(symzero(inner_at_j(4)+symexact(1/2)) == "proved");
mathdisplay(outer_at_j);
mathdisplay(inner_at_j);

% Variational equations from scalar and algebra-derived actions.
syms displacement speed acceleration mass stiffness real;
spring_action = (mass*speed^2-stiffness*displacement^2)/2;
spring_equations = symeulerlagrange(spring_action, displacement, speed, acceleration);
assert(symzero(spring_equations(1)-mass*acceleration-stiffness*displacement) == "proved");
energy = (mass*speed^2+stiffness*displacement^2)/2;
energy_rate = symfrechet(energy, [displacement;speed], [speed;-stiffness*displacement/mass]);
assert(symzero(energy_rate) == "proved");

syms xi eta vx vy ax ay real;
qin = symfromcomponents([0;xi;eta;0], H);
vin = symfromcomponents([0;vx;vy;0], H);
potential = symcomponents(qin*qin);
kinetic = symcomponents(vin*vin);
scalar_action = (potential(1)-kinetic(1))/2;
equations = symeulerlagrange(scalar_action, [xi;eta], [vx;vy], [ax;ay]);
assert(symzero(equations(1)-ax-xi) == "proved");
assert(symzero(equations(2)-ay-eta) == "proved");
mathdisplay(spring_equations);
mathdisplay(equations);

% Exterior derivative and wedge in explicit coordinates.
syms formx formy formz real;
form_coordinates = [formx;formy;formz];
first_form = [0;0;formx*formy];
first_exterior = symform("exterior", first_form, form_coordinates, options(degree=1));
assert(symzero(first_exterior(1)) == "proved");
assert(symzero(first_exterior(2)-formy) == "proved");
assert(symzero(first_exterior(3)-formx) == "proved");
second_exterior = symform("exterior", first_exterior, form_coordinates, options(degree=2));
assert(symzero(second_exterior(1)) == "proved");
dx_form = symexact([1;0;0]);
dy_form = symexact([0;1;0]);
wedge_form = symform("wedge", dx_form, form_coordinates, options(degree=1, other_degree=1, other=dy_form));
reversed_wedge = symform("wedge", dy_form, form_coordinates, options(degree=1, other_degree=1, other=dx_form));
assert(symzero(wedge_form(1)-1) == "proved");
assert(symzero(reversed_wedge(1)+1) == "proved");
mathdisplay(first_exterior);
