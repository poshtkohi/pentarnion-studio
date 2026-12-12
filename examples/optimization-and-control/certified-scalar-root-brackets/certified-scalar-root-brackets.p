% Certify the only real root of exp(x)-2 in [0,1] and refine its exact bracket.
use_algebra("A_gamma",gamma=1);
syms x real;
record root_certificate=sympoly("certify_root",exp(x)-2,x,options(lower=0,upper=1,bits=192,bisections=64));
assert(root_certificate.outcome=="unique_root");
assert(root_certificate.root_count==1);
assert(root_certificate.verification=="interval_certified");
assert(evalf(root_certificate.value(2,1)-root_certificate.value(1,1))<1e-18);
display(root_certificate.text);
mathdisplay(root_certificate.value);

% Same-sign endpoint values yield a rigorous exclusion once monotonicity is proved.
record excluded=sympoly("certify_root",x*(x-1)+1,x,options(lower="3/4",upper=5));
assert(excluded.outcome=="excluded");
assert(excluded.root_count==0);
assert(excluded.proof=="monotone_equal_endpoint_signs");

% A denominator exclusion prevents a false intermediate-value argument.
record pole=sympoly("certify_root",1/x,x,options(lower=-1,upper=1));
assert(pole.outcome=="inconclusive");
assert(pole.has_value==0);
display(pole.diagnostic);
