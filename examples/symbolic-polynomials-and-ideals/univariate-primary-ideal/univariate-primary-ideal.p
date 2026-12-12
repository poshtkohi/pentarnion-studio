% Recover a repeated rational and irreducible quadratic component over Q.
syms x real;
symbolic common=(x-1)^3*(x^2+1)^2;
symbolic first=common*(x+2);
symbolic second=common*(x+3);
record decomposition=sympoly("primary_univariate",[first;second],x);
assert(decomposition.outcome=="decomposed");
assert(decomposition.verification=="exact_primary_and_crt_checked");
assert(symzero(decomposition.monic_generator-common)=="proved");
assert(symzero(decomposition.radical_generator-(x-1)*(x^2+1))=="proved");
symbolic certificate=decomposition.bezout(1)*first+decomposition.bezout(2)*second;
assert(symzero(certificate-common)=="proved");
assert(symzero(decomposition.value(1,2)*decomposition.value(2,2)-common)=="proved");
mathdisplay(decomposition.value);
