syms x real;

record positive=sympoly("quartic_sos",x^4-x^2+1,[x]);
assert(positive.sos_status=="verified_sos" && positive.rational_gram==1);
mathdisplay(positive.value);

record boundary=sympoly("quartic_sos",(x^2-2)^2,[x]);
assert(boundary.gram_feasible_kind=="singleton" && boundary.rational_gram==1);
mathdisplay(boundary.value);

record changes_sign=sympoly("quartic_sos",x^4-x^2,[x]);
assert(changes_sign.coverage_complete==1 && changes_sign.sos_status=="not_nonnegative");
