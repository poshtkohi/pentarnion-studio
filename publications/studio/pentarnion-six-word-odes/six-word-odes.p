% Section 4.3 asks how much the initial velocity can change when we move C
% or a pair of brackets in a quadratic ODE. Each run below evaluates a field
% W and its state Jacobian at the same point. Time integration is unnecessary
% because the instantaneous velocity is already W(C,p0).
% The algebra is A_1. Write the state as p = w + x*i + y*j + z*k + u*ell.
use_algebra("A_gamma",gamma=1);

% The semicolon in an ODE signature separates the evolving state p from
% the fixed parameter C. Read the words in pairs: C occurs first in 1/2,
% in the middle in 3/4, and last in 5/6. Within each pair only the brackets
% move. In this algebra (C*p)*p and C*(p*p) can have different values.
native ode flow1(t, pentarnion p; pentarnion C) { p' = (C*p)*p; }
native ode flow2(t, pentarnion p; pentarnion C) { p' = C*(p*p); }
native ode flow3(t, pentarnion p; pentarnion C) { p' = (p*C)*p; }
native ode flow4(t, pentarnion p; pentarnion C) { p' = p*(C*p); }
native ode flow5(t, pentarnion p; pentarnion C) { p' = (p*p)*C; }
native ode flow6(t, pentarnion p; pentarnion C) { p' = p*(p*C); }

% Each word function evaluates the right-hand side of the matching flow at
% a supplied state. Keep its brackets in step with the ODE above. Below we
% call wordN for the velocity and ask jacobian(flowN,...) for its derivatives.
native function pentarnion word1(pentarnion p, pentarnion C) { return (C*p)*p; }
native function pentarnion word2(pentarnion p, pentarnion C) { return C*(p*p); }
native function pentarnion word3(pentarnion p, pentarnion C) { return (p*C)*p; }
native function pentarnion word4(pentarnion p, pentarnion C) { return p*(C*p); }
native function pentarnion word5(pentarnion p, pentarnion C) { return (p*p)*C; }
native function pentarnion word6(pentarnion p, pentarnion C) { return p*(p*C); }

% Store one equation as a 5-by-6 block [W | J]. Row m contains the velocity
% of one output coordinate and its derivatives with respect to w,x,y,z,u.
% coeff uses basis indices 0..4 for 1,i,j,k,ell, in that order.
function matrix native_block(pentarnion value, matrix J) {
    matrix column = [coeff(value,0);coeff(value,1);coeff(value,2);coeff(value,3);coeff(value,4)];
    return [column,J];
}

% p0 has coordinates (1,0,0,1,1). Binding C to i means that only the five
% coordinates of p vary under differentiation. For example, applying the
% Jacobian of flow1 to a perturbation h gives (C*h)*p + (C*p)*h.
pentarnion C0 = i;
pentarnion p0 = 1+k+ell;
options fixed = options(parameters=options(C=C0));
matrix native1 = native_block(word1(p0,C0), jacobian(flow1,p0,fixed));
matrix native2 = native_block(word2(p0,C0), jacobian(flow2,p0,fixed));
matrix native3 = native_block(word3(p0,C0), jacobian(flow3,p0,fixed));
matrix native4 = native_block(word4(p0,C0), jacobian(flow4,p0,fixed));
matrix native5 = native_block(word5(p0,C0), jacobian(flow5,p0,fixed));
matrix native6 = native_block(word6(p0,C0), jacobian(flow6,p0,fixed));

% Build a second calculation from the symbolic coordinates of each flow.
% In the generated names, p_0 is the scalar coordinate of p, whereas the
% script variable p0 above denotes the entire initial pentarnion.
% "parameters" binds C alone. "point" binds both C and p for evaluating J.
symbolic_matrix constant_state = symexactmatrix("[1;0;0;1;1]");
record parameters = options(C_0=0,C_1=1,C_2=0,C_3=0,C_4=0);
record point = options(p_0=1,p_1=0,p_2=0,p_3=1,p_4=1,C_0=0,C_1=1,C_2=0,C_3=0,C_4=0);
function matrix symbolic_block(symbolic_model model, symbolic_matrix constant_state,
                               record parameters, record point) {
    % symresidual computes q' - W(C,q) for a trial curve q(t). Choosing
    % q(t) = p0 makes q' zero, so reversing the sign gives W(C,p0).
    matrix column = -symnumeric(symresidual(model,constant_state),parameters);
    % Differentiate the original model first, then evaluate at the point.
    % Keeping p symbolic until this step preserves the state dependence.
    matrix J = symnumeric(symjacobian(model),point);
    return [column,J];
}
matrix symbolic1 = symbolic_block(symode(flow1),constant_state,parameters,point);
matrix symbolic2 = symbolic_block(symode(flow2),constant_state,parameters,point);
matrix symbolic3 = symbolic_block(symode(flow3),constant_state,parameters,point);
matrix symbolic4 = symbolic_block(symode(flow4),constant_state,parameters,point);
matrix symbolic5 = symbolic_block(symode(flow5),constant_state,parameters,point);
matrix symbolic6 = symbolic_block(symode(flow6),constant_state,parameters,point);

% Global identity. Write [a,b,c] = (a*b)*c - a*(b*c). The differences
% W1-W2, W3-W4 and W5-W6 are [C,p,p], [p,C,p] and [p,p,C].
% In A_1, [x,x,x] = 0. Substituting x = p+s*C and taking the coefficient
% of the real scalar s gives the sum of these three associators as zero.
% symexpand checks this in exact arithmetic in Q(sqrt(2)), leaving all ten
% coordinates of C and p free. Each symcoeff assertion tests one polynomial.
record alternating = symexpand(
    "((C*p)*p)-C*(p*p)+((p*C)*p)-p*(C*p)+((p*p)*C)-p*(p*C)",
    options(pentarnions="C,p",gamma="1"));
for (n=0:4) {
    assert(symcoeff(alternating,n) == "0");
}

% Numerical checks at p0. Stacking six 5-by-6 blocks gives a 30-by-6 array.
% "discrepancy" compares all entries from the compiled and symbolic routes.
% "signed_sum" applies the alternating signs to the six blocks themselves.
% Its first column tests the field identity. Its other five columns test
% the derivative of that identity with C fixed. The Frobenius norm combines
% the entries as the square root of the sum of their squares.
matrix compiled = [native1;native2;native3;native4;native5;native6];
matrix symbolic_values = [symbolic1;symbolic2;symbolic3;symbolic4;symbolic5;symbolic6];
real discrepancy = norm(compiled-symbolic_values,"fro");
real signed_sum = norm(native1-native2+native3-native4+native5-native6,"fro");
assert(discrepancy < 1e-12 && signed_sum < 1e-12);

% The paper reports the scalar and j components divided by sqrt(2).
% Multiplying the tabulated numbers by sqrt(2) restores their actual scale.
% For flow1, for instance, those velocities are sqrt(2) and -2*sqrt(2).
matrix scalar_reference = sqrt(2)*[1;0;-1;1;0;-1];
matrix j_reference = sqrt(2)*[-2;-2;0;0;2;2];
matrix identifiers = zeros(30,2);
for (word_index = 1:6) {
    % Studio matrix rows begin at 1. In each five-row block the scalar
    % sits in first_row and j sits two rows later (basis index 2).
    integer first_row = 5*(word_index-1)+1;
    assert(abs(compiled(first_row,1)-scalar_reference(word_index)) < 1e-12);
    assert(abs(compiled(first_row+2,1)-j_reference(word_index)) < 1e-12);
    for (component_index = 0:4) {
        identifiers(first_row+component_index,1) = word_index;
        identifiers(first_row+component_index,2) = component_index;
    }
}
% Prefix each row with the word (1..6) and output component (0..4).
% A CSV row with word=1 and component=0 therefore gives the scalar
% velocity of flow1, followed by its five partial derivatives at p0.
% verify-six-words.py reads this file and checks it against the
% multiplication table using an independent implementation of the product rule.
path output_dir = fs.project_root().join("results");
fs.create_directory(output_dir);
writematrix([identifiers,compiled],"results/six-word-values-and-jacobians.csv",
    options(header="word,component,value,d_w,d_x,d_y,d_z,d_u"));
display("Compiled versus symbolic (Frobenius norm):",discrepancy);
display("Alternating sum of compiled field/Jacobian blocks (Frobenius norm):",signed_sum);
display("Exact alternating sum for symbolic C and p: all five coordinate polynomials vanish.");

