% Subtract a large common part in the complex domain, keeping the much smaller imaginary coordinate.
mpcomplex near_one = mpcomplex("1+I*1e-90", 180);
mpcomplex anchor = mpcomplex("1", 180);
mpcomplex difference = near_one - anchor;
mpreal surviving = imagpart(difference);
assert(difference != mpcomplex("0", 180));
assert(realpart(difference) == 0 && surviving > 0);
assert(abs(evalf(surviving)/1e-90 - 1) < 1e-14);
mpcomplex square_root = sqrt(mpcomplex("-4", 140));
assert(square_root == mpcomplex("2*I", 140));
mathdisplay(difference);
mathdisplay(surviving);
