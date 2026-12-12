% Use dedicated exact types for integers larger than 64 bits and rational arithmetic. A conversion to machine precision is explicit.
bigint boundary = bigint("2^100");
bigint large = boundary + 1;
bigint low_bit = large - boundary;
assert(low_bit == 1 && large > boundary);
bigint product = large * 2;
assert(product - large == large);

rational third = rational(1, 3);
rational one = third + rational(2, 3);
assert(one == 1);
assert(rational(2)^(-3) == rational(1, 8));
rational widened = low_bit;
widened = widened + third;
assert(widened == rational(4, 3));
assert(abs(evalf(third) - 1/3) < 1e-15);
mathdisplay(large);
mathdisplay(widened);
