% Exact Hamilton cubic certification in the real coordinate u=tan(t/2).
clear;
algebra H = builtin_algebra("quaternion");
syms u real;

function void require_status(string actual, string expected) {
    if (actual=="unknown") {
        display("INCOMPLETE cubic trigonometric");
    } else if (actual!=expected) {
        display("FAIL cubic trigonometric");
    }
    assert(actual==expected);
}

function void prove_components(string label, symbolic_matrix coordinates) {
    string result_1 = symzero(expand(coordinates(1)));
    string result_i = symzero(expand(coordinates(2)));
    string result_j = symzero(expand(coordinates(3)));
    string result_k = symzero(expand(coordinates(4)));
    display("PROOF",label,"1",result_1);
    display("PROOF",label,"i",result_i);
    display("PROOF",label,"j",result_j);
    display("PROOF",label,"k",result_k);
    require_status(result_1,"proved");
    require_status(result_i,"proved");
    require_status(result_j,"proved");
    require_status(result_k,"proved");
}

function symbolic_matrix trigonometric_coordinates(symbolic cosine, symbolic sine) {
    symbolic h = 2+cosine-sine;
    symbolic x = symexact(7/2)+1/(2*h);
    symbolic y = sine-symexact(1/2)-1/(2*h);
    symbolic z = -cosine-(cosine+sine)/(2*h);
    return [0;x;(3*y-4*z)/5;(4*y+3*z)/5];
}

display("Cubic trigonometric quaternion ODE. Hamilton basis (1, i, j, k).");
display("Evidence: exact rational-polynomial normalisation in Studio.");
A = symfromcomponents(symexactmatrix("[3025/180;-3035/180;-453/180;821/180]"),H);
B = symfromcomponents(symexactmatrix("[530/180;830/180;402/180;436/180]"),H);
C = symfromcomponents(symexactmatrix("[140/180;-220/180;-36/180;52/180]"),H);
D = symfromcomponents(symexactmatrix("[40/180;40/180;24/180;32/180]"),H);

v = 1+u^2;
g = u^2-2*u+3;
W = v*g;
N = v*(77*u^2-130*u+183)/4;
P = symfromcomponents([0;v*(4*u^2-7*u+11);
    (-9*u^4+21*u^3-29*u^2+17*u+8)/5;
    (u^4+6*u^3-44*u^2+62*u-37)/10],H);

% The independent closed form has h=2+cos(t)-sin(t).
% On the half-angle chart, cos(t)=(1-u^2)/v, sin(t)=2*u/v and h=g/v.
% Form W times the paper's X,Y,Z before applying its rotation in j,k.
cos_numerator = 1-u^2;
sin_numerator = 2*u;
x_numerator = (7*W+v^2)/2;
y_numerator = sin_numerator*g-(W+v^2)/2;
z_numerator = -cos_numerator*g-(cos_numerator+sin_numerator)*v/2;
reference_numerator = [0;x_numerator;(3*y_numerator-4*z_numerator)/5;
    (4*y_numerator+3*z_numerator)/5];
prove_components("closed-form chart",symcomponents(P)-reference_numerator);

% Positivity follows from the real squares in v and in the proved form of g.
string positive_factor_identity = symzero(expand(g-((u-1)^2+2)));
display("PROOF positive denominator factor",positive_factor_identity);
require_status(positive_factor_identity,"proved");
display("Domain guard: W=(1+u^2)*((u-1)^2+2)>0 on the full real chart.");

square_residual = symcomponents(P*P)+[N*W;0;0;0];
prove_components("square",square_residual);

% Apply d/du to the four components before reconstructing the Hamilton element.
% Since du/dt=(1+u^2)/2, clear W^2 in the chain-rule expression for q'(t).
% P*P=-N*W cancels the extra denominator in the cubic term. B,C,D stay on the left.
dP = symfromcomponents(diff(symcomponents(P),u),H);
dW = diff(W,u);
derivative_numerator = (v/2)*(W*dP-dW*P);
right_numerator = A*W^2+(B*P)*W-C*(N*W)-(D*P)*N;
prove_components("residual",symcomponents(derivative_numerator-right_numerator));

% At t=0, u=0. Compare P(0) with W(0) times the exact initial state.
initial_state = symexactmatrix("[0;11/3;8/15;-37/30]");
initial_numerator = symcompose(symcomponents(P),[u],symexactmatrix("[0]"));
initial_denominator = symcompose(W,[u],symexactmatrix("[0]"));
prove_components("initial",initial_numerator-initial_state*initial_denominator);

% On the unit circle, (c-s)^2+(c+s)^2=2 so h>=2-sqrt(2)>0.
% Thus the original formula extends smoothly through each odd multiple of pi.
% Its smoothness plus equality off the chart poles proves the ODE there by continuity.
syms c s real;
string circle_bound_identity = symzero(expand((c-s)^2+(c+s)^2-2*(c^2+s^2)));
display("PROOF original denominator bound identity",circle_bound_identity);
require_status(circle_bound_identity,"proved");
display("Domain guard: h=2+c-s >= 2-sqrt(2)>0 on c^2+s^2=1.");

% The leading coefficients of P/W give the common limit at u=+/-infinity.
% Compare their ratio with the independent formula evaluated at t=pi.
leading_numerator = diff(diff(diff(diff(symcomponents(P),u),u),u),u);
leading_denominator = diff(diff(diff(diff(W,u),u),u),u);
true_odd_pi = trigonometric_coordinates(cos(symexact(pi)),sin(symexact(pi)));
prove_components("chart extension",leading_numerator-true_odd_pi*leading_denominator);

% The sine and cosine addition rules act as this exact rotation on every
% point of the unit circle. A full turn preserves the reference coordinate
% formulas throughout the period, including the half-angle chart poles.
sine_turn = sin(symexact(2*pi));
cosine_turn = cos(symexact(2*pi));
turned_cosine = c*cosine_turn-s*sine_turn;
turned_sine = s*cosine_turn+c*sine_turn;
prove_components("period",trigonometric_coordinates(turned_cosine,turned_sine)-
    trigonometric_coordinates(c,s));
prove_components("closure",trigonometric_coordinates(cosine_turn,sine_turn)-initial_state);
display("Period 2*pi: exact addition formulas over the unit circle.");

% Negative control: swap only the B*P product. A nonzero exact witness at
% u=0 disproves the mutant identity without using a sampled tolerance.
wrong_order = A*W^2+(P*B)*W-C*(N*W)-(D*P)*N;
wrong_components = symcomponents(derivative_numerator-wrong_order);
wrong_initial_i = symcompose(wrong_components(2),[u],symexactmatrix("[0]"));
string mutant_status = symzero(expand(wrong_initial_i));
display("PROOF altered product order is zero at witness",mutant_status);
require_status(mutant_status,"disproved");
display("PASS cubic trigonometric");
