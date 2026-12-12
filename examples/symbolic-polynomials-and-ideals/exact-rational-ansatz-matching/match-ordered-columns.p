% Recover exact constants with a rational trajectory dictionary.
syms s real;
symbolic_matrix rational_terms = [1/(1+s),s/(1+s)];
record r = sympoly("match_rational_ansatz",rational_terms,s,options(target=(2-3*s)/(1+s)));
assert(r.outcome=="unique_match" && symnumeric(r.value(1))==2 && symnumeric(r.value(2))==-3);
mathdisplay(r.value);

% Symbolic auxiliary relations can represent prescribed trigonometric branches.
syms u v real;
record circle = sympoly("match_rational_ansatz",[u^2,v^2],[u;v],options(target=1,relations=u^2+v^2-1));
assert(circle.outcome=="unique_match" && symnumeric(circle.value(1))==1 && symnumeric(circle.value(2))==1);

% Guarded equality. Cancelling gx/gx preserves gx != 0 and removes the spurious gx=0 branch.
syms gx gy real;
symbolic_matrix guarded_column=[gy];
record guarded_match=sympoly("match_rational_ansatz",guarded_column,[gx;gy],
    options(target=1+(gx/gx-1),relations=gx*(gy-1)));
assert(guarded_match.outcome=="unique_match" && symnumeric(guarded_match.value(1))==1);
assert(guarded_match.domain_conditions!="[]");

% Lower all six quadratic words in A and B, with C once per word.
algebra O = builtin_algebra("octonion");
element<O> A = symexact("1")*O.e1;
element<O> B = symexact("1")*O.e3;
element<O> C = (1/(1+s))*O.e2 + s*O.e4;
W1 = symcomponents((C*A)*B);
W2 = symcomponents(C*(A*B));
W3 = symcomponents((A*C)*B);
W4 = symcomponents(A*(C*B));
W5 = symcomponents((A*B)*C);
W6 = symcomponents(A*(B*C));
symbolic_matrix words = [W1(1),W2(1),W3(1),W4(1),W5(1),W6(1);
                         W1(2),W2(2),W3(2),W4(2),W5(2),W6(2);
                         W1(3),W2(3),W3(3),W4(3),W5(3),W6(3);
                         W1(4),W2(4),W3(4),W4(4),W5(4),W6(4);
                         W1(5),W2(5),W3(5),W4(5),W5(5),W6(5);
                         W1(6),W2(6),W3(6),W4(6),W5(6),W6(6);
                         W1(7),W2(7),W3(7),W4(7),W5(7),W6(7);
                         W1(8),W2(8),W3(8),W4(8),W5(8),W6(8)];
record matched = sympoly("match_rational_ansatz",words,s,options(target=2*W1-W2+3*W6,
    word_labels="(C*A)*B|C*(A*B)|(A*C)*B|A*(C*B)|(A*B)*C|A*(B*C)"));
assert(matched.coefficient_count==6 && matched.outcome=="affine_family" && matched.free_count>=1);
mathdisplay(matched.value);
