% An exact attracting sublevel for x' = -x + x^3 near x=0.
syms x real;
symbolic candidate=x^2;
symbolic lower=symexact("-1/2");
symbolic upper=symexact("1/2");

% On the box, -dV/dt - (3/2)*x^2 = 2*x^2*(1/4-x^2).
record proof=sympoly("verify_regional_lyapunov",-x+x^3,x,options(candidate=candidate,equilibrium=0,lower=lower,upper=upper,level="1/8",positive_margin=1,decrease_margin="3/2",decrease_squares=[2,1,x]));
assert(proof.outcome=="certified_invariant_attracting_sublevel");
assert(proof.positive_identity_verified==1 && proof.decrease_identity_verified==1);
assert(symtruth(sympredicate("eq",4*proof.boundary_lower_bound-1))=="true");
mathdisplay(proof.value(1));
mathdisplay(proof.value(2));
display(proof.outcome);

% The same identities do not certify a level touching the boundary.
record marginal=sympoly("verify_regional_lyapunov",-x+x^3,x,options(candidate=candidate,equilibrium=0,lower=lower,upper=upper,level="1/4",positive_margin=1,decrease_margin="3/2",decrease_squares=[2,1,x]));
assert(marginal.outcome=="certificate_not_verified" && marginal.level_inside_box==0);
