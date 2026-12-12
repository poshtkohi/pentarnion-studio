syms x y real;
record exact=sympoly("shapley_polynomial_density",x*y+x^2,[x;y],
    options(density=1+x*y/2,lower=[-1;-1],upper=[1;1]));
assert(exact.outcome=="attributed" && exact.exact_subset_count==4);
assert(symzero(exact.effects(1)-symexact("559/734"))=="proved");
assert(symzero(exact.effects(2)-symexact("175/734"))=="proved");
mathdisplay(exact.effects);

record bounded=sympoly("shapley_polynomial_density",x*y,[x;y],
    options(density=2+x+y+x*y,lower=[0;0],upper=[1;1],box_depth=5));
assert(bounded.outcome=="attribution_enclosed" && bounded.exact_subset_count==2);
assert(evalf(bounded.value(1,1))<=0.5 && evalf(bounded.value(1,2))>=0.5);
mathdisplay(bounded.value);
