syms x real;
% After shifting by the lower endpoint, integrate (1+u^2)*exp(-2*u).
record area=sympoly("certify_exponential_integral",(x-2)^2+1,x,
    options(lower=2,rate=2,panels=512,tolerance="1/1000"));
assert(area.outcome=="enclosed" && area.tail_target_met==1);
assert(evalf(area.value(1,1))<0.75 && evalf(area.value(2,1))>0.75);
mathdisplay(area.value);
display(area.tail_cutoff,area.tail_bound);

% The enclosure stays rigorous even when the imposed tail budget misses the requested tolerance.
record limited=sympoly("certify_exponential_integral",(x-2)^2+1,x,
    options(lower=2,rate=2,panels=512,max_tail_doublings=0,tolerance="1/1000"));
assert(limited.outcome=="enclosed_width_not_met" && limited.tail_target_met==0);

record pole=sympoly("certify_exponential_integral",1/(x-3),x,options(lower=2,rate=2));
assert(pole.outcome=="domain_pole_or_exclusion" && pole.has_value==0);
