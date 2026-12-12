% Exact three-valued conditions and ordered piecewise specialization.
syms x real;
record negative_x = sympredicate("lt", x);
record central_x = sympredicate("and", sympredicate("ge", x), sympredicate("le", x, 1));
record outside = sympredicate("not", central_x);

assert(symtruth(central_x) == "unknown");
assert(symtruth(central_x, options(x="1/3")) == "true");
assert(symtruth(outside, options(x="5/4")) == "true");

% The first expression has a pole at x=0, but its guard is false there.
record response = sympiecewise(negative_x, 1/x, central_x, x^2, 1);
record at_zero = symselect(response, options(x=0));
assert(at_zero.status == "selected");
assert(at_zero.branch == 2);
assert(symzero(at_zero.value) == "proved");
record at_half = symselect(response, options(x="1/2"));
assert(symzero(at_half.value-symexact("1/4")) == "proved");
record above = symselect(response, options(x=2));
assert(above.status == "otherwise");

% At an unknown first match, the engine cannot use a later branch.
record deferred = symselect(response);
assert(deferred.status == "unresolved");

% Cancellation preserves the original denominator's exclusion.
record quotient_is_one = sympredicate("eq", x/x, 1);
assert(symtruth(quotient_is_one, options(x=0)) == "unknown");

display(response.text);
mathdisplay(at_half.value);
