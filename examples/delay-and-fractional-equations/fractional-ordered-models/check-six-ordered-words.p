use_algebra("A_gamma", gamma=1);

% Six ordered quadratic words. Multiplication is not reassociated.
ode fractional_brackets(t, pentarnion p; pentarnion C) {
    p' = (1/40)*((C*p)*p) - (1/50)*(C*(p*p))
         + (1/60)*((p*C)*p) + (1/70)*(p*(C*p))
         - (1/80)*((p*p)*C) + (1/90)*(p*(p*C));
}
pentarnion start_value=1/2+i/5-j/7+k/9+ell/11;
pentarnion coefficient=i+j/3+ell/4;
record problem=fdemodel(fractional_brackets,start_value,options(alpha="1/2",t0=0));
assert(problem.coordinate_count==5 && problem.operator=="caputo");
mathdisplay(problem);

% Independently compare the symbolic expansion with direct typed evaluation.
matrix rhs_at_start=symnumeric(problem.equations,options(
    p_0=coeff(start_value,0),p_1=coeff(start_value,1),p_2=coeff(start_value,2),
    p_3=coeff(start_value,3),p_4=coeff(start_value,4),
    C_0=coeff(coefficient,0),C_1=coeff(coefficient,1),C_2=coeff(coefficient,2),
    C_3=coeff(coefficient,3),C_4=coeff(coefficient,4)));
pentarnion checked_rhs=(1/40)*((coefficient*start_value)*start_value)
    -(1/50)*(coefficient*(start_value*start_value))
    +(1/60)*((start_value*coefficient)*start_value)
    +(1/70)*(start_value*(coefficient*start_value))
    -(1/80)*((start_value*start_value)*coefficient)
    +(1/90)*(start_value*(start_value*coefficient));
assert(norm(rhs_at_start-[coeff(checked_rhs,0);coeff(checked_rhs,1);coeff(checked_rhs,2);
    coeff(checked_rhs,3);coeff(checked_rhs,4)])<1e-12);

record trajectory=fdesolve(fractional_brackets,start_value,options(alpha="1/2",t0=0,t1=1/2,
    steps=32,method="pece",parameters=options(C=coefficient)));
assert(trajectory.completed==1);
assert(norm(trajectory.rhs_values(1,:)-rhs_at_start')<1e-12);
figure(1);
plot(trajectory.t,trajectory.values(:,1));
title("Scalar coordinate of the half-order bracket model");
