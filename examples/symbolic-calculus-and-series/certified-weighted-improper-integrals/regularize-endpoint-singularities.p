syms x real;
record beta=sympoly("certify_weighted_improper_integral",symexact("1"),x,
    options(lower=0,upper=1,lower_exponent="-1/2",upper_exponent="-1/2",panels=256));
assert(beta.outcome=="enclosed");
real pi_value=evalf(symexact("pi"));
assert(evalf(beta.value(1,1))<pi_value && evalf(beta.value(2,1))>pi_value);
mathdisplay(beta.value);

% Integrate x^(-1/2)/(1+x) on the positive half-line.
record tail=sympoly("certify_weighted_improper_integral",1/(1+x),x,
    options(lower=0,lower_exponent="-1/2",panels=256));
assert(tail.outcome=="enclosed");
assert(evalf(tail.value(1,1))<pi_value && evalf(tail.value(2,1))>pi_value);
display(tail.weighted_endpoint_data);

record divergent_case=sympoly("certify_weighted_improper_integral",-1/x,x,options(lower=0,upper=1));
assert(divergent_case.outcome=="divergent_negative" && divergent_case.has_value==0);
