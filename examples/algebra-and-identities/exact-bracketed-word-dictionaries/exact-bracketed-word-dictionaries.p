% Exact relations between bracketed words
% Each original expression is lowered through its own algebra multiplication table. Form a matrix with one component row per basis element and one column per word. The exact coefficient kernel identifies relations that hold for all values of the real symbol a.

syms a real;

% Quaternion example
% The two bracketings both yield −a in the scalar coordinate. The difference of the two words vanishes.

algebra H = builtin_algebra("quaternion");
element<H> hleft = ((a*H.i)*H.j)*H.k;
element<H> hright = (a*H.i)*(H.j*H.k);
display("Left word",symoriginal(hleft));
display("Right word",symoriginal(hright));
hleft_components = symcomponents(hleft);
hright_components = symcomponents(hright);
hwords = [hleft_components(1),hright_components(1);
          hleft_components(2),hright_components(2);
          hleft_components(3),hright_components(3);
          hleft_components(4),hright_components(4)];
record hrelations = sympoly("word_dependencies",hwords,a,options(word_count=2,component_count=4,
    word_labels="((a*H.i)*H.j)*H.k|(a*H.i)*(H.j*H.k)"));
assert(hrelations.verification == "exact_residual_verified");
assert(symnumeric(hrelations.value(1)) == -1);
assert(symnumeric(hrelations.value(2)) == 1);
mathdisplay(hrelations);

% Octonion example
% The two bracketings yield a and −a along e6. Their sum vanishes. Their difference gives the associator 2*a*e6.

algebra O = builtin_algebra("octonion");
element<O> oleft = ((a*O.e1)*O.e3)*O.e4;
element<O> oright = (a*O.e1)*(O.e3*O.e4);
display("Left word",symoriginal(oleft));
display("Right word",symoriginal(oright));
oleft_components = symcomponents(oleft);
oright_components = symcomponents(oright);
owords = [oleft_components(1),oright_components(1);
          oleft_components(2),oright_components(2);
          oleft_components(3),oright_components(3);
          oleft_components(4),oright_components(4);
          oleft_components(5),oright_components(5);
          oleft_components(6),oright_components(6);
          oleft_components(7),oright_components(7);
          oleft_components(8),oright_components(8)];
record orelations = sympoly("word_dependencies",owords,a,options(word_count=2,component_count=8,
    word_labels="((a*O.e1)*O.e3)*O.e4|(a*O.e1)*(O.e3*O.e4)"));
assert(orelations.verification == "exact_residual_verified");
assert(symnumeric(orelations.value(1)) == 1);
assert(symnumeric(orelations.value(2)) == 1);
assert(symnumeric(oleft_components(7)-oright_components(7),options(a=1)) == 2);
mathdisplay(orelations);
