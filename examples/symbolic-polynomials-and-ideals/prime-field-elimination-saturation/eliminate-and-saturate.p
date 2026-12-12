syms x y z real;
symbolic zero_generator=symexact(0);
symbolic_matrix original=[x-y^2;x*z-1];
record projected=sympoly("modular_eliminate",original,[x;y;z],options(prime=5,eliminate=1));
assert(projected.eliminated_count==1 && projected.is_reduced_basis==1);
symbolic_matrix g=projected.value;
symbolic_matrix multipliers=projected.certificate;
record projection_check=sympoly("modular_normal_form",g(1,1)-y^2*z-4,[x;y;z],options(prime=5,rhs=zero_generator));
assert(projection_check.member==1);
record combination_check=sympoly("modular_normal_form",g(1,1)-multipliers(1,1)*original(1,1)-multipliers(1,2)*original(2,1),[x;y;z],options(prime=5,rhs=zero_generator));
assert(combination_check.member==1);
mathdisplay(g);

% Inverting x removes the component supported entirely on x=0.
symbolic_matrix product_ideal=[x^2*y;x*y^2];
record saturation=sympoly("modular_saturate",product_ideal,[x;y],options(prime=5,factor=x));
symbolic_matrix h=saturation.value;
symbolic_matrix powers=saturation.saturation_exponents;
symbolic_matrix cleared=saturation.certificate;
assert(symzero(h(1,1)-y)=="proved");
record saturation_check=sympoly("modular_normal_form",x^(powers(1,1))*h(1,1)-cleared(1,1)*product_ideal(1,1)-cleared(1,2)*product_ideal(2,1),[x;y],options(prime=5,rhs=zero_generator));
assert(saturation_check.member==1);
mathdisplay(h);
mathdisplay(powers);
