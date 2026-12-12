% Retain increments far beyond binary64 precision with a dedicated rounded real type.
mpreal origin = mpreal("1e80", 160);
mpreal offset = (origin + 1) - origin;
assert(offset == 1);
mpreal square_root = sqrt(mpreal("4", 100));
assert(square_root == 2);
mpreal exact_third = mpreal(rational(1, 3), 140);
assert(exact_third > 0 && exact_third < 1);
assert(abs(evalf(exact_third) - 1/3) < 1e-15);
mathdisplay(offset);
mathdisplay(exact_third);
