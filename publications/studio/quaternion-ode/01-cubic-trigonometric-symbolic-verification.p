% Verify the trigonometric closed form directly in Hamilton coordinates.
clear;
algebra H = builtin_algebra("quaternion");
syms t real;

function void require_status(string actual, string expected) {
    if (actual=="unknown") {
        display("INCOMPLETE cubic trigonometric");
    } else if (actual!=expected) {
        display("FAIL cubic trigonometric");
    }
    assert(actual==expected);
}

function void prove_zero(string label, symbolic expression) {
    string status = symzero(expression);
    display("PROOF",label,status);
    require_status(status,"proved");
}

function string report_component(string label, string component, symbolic expression) {
    string status = symzero(expression);
    display("PROOF",label,component,status);
    return status;
}

function void prove_components(string label, symbolic_matrix values) {
    string real_status = report_component(label,"1",values(1));
    string i_status = report_component(label,"i",values(2));
    string j_status = report_component(label,"j",values(3));
    string k_status = report_component(label,"k",values(4));
    require_status(real_status,"proved");
    require_status(i_status,"proved");
    require_status(j_status,"proved");
    require_status(k_status,"proved");
}

display("MODEL cubic trigonometric");
display("BASIS Hamilton (1,i,j,k)");

% On the unit circle, (cos(t)-sin(t))^2 <= 2 by the following identity.
symbolic cosine = cos(t);
symbolic sine = sin(t);
prove_zero("unit circle bound",expand((cosine-sine)^2+(cosine+sine)^2-2));
symbolic root_two = sqrt(symexact("2"));
prove_zero("positive lower bound identity",expand((2-root_two)*(2+root_two)-2));
% The principal root is nonnegative, so 2-root_two=2/(2+root_two)>0.
display("DOMAIN real t, h >= 2-sqrt(2) > 0");

A = symfromcomponents(symexactmatrix("[3025/180;-3035/180;-453/180;821/180]"),H);
B = symfromcomponents(symexactmatrix("[530/180;830/180;402/180;436/180]"),H);
C = symfromcomponents(symexactmatrix("[140/180;-220/180;-36/180;52/180]"),H);
D = symfromcomponents(symexactmatrix("[40/180;40/180;24/180;32/180]"),H);

symbolic h = 2+cos(t)-sin(t);
symbolic X = symexact("7/2")+1/(2*h);
symbolic Y = sin(t)-symexact("1/2")-1/(2*h);
symbolic Z = -cos(t)-(cos(t)+sin(t))/(2*h);
symbolic_element Q = symfromcomponents([0;X;(3*Y-4*Z)/5;(4*Y+3*Z)/5],H);
symbolic_matrix coordinates = symcomponents(Q);
symbolic_element dQ = symfromcomponents(symdiff(coordinates,t),H);
symbolic_element F = A+B*Q+C*(Q*Q)+D*((Q*Q)*Q);
symbolic_matrix residual = symcomponents(dQ-F);
prove_components("residual",residual);

symbolic_matrix initial_state = symexactmatrix("[0;11/3;8/15;-37/30]");
prove_components("initial",symcompose(coordinates,t,symexact(0))-initial_state);

% Apply the angle-addition laws to the two functions used by every component.
symbolic full_turn = symexact("2*pi");
prove_zero("period cosine",cosine*cos(full_turn)-sine*sin(full_turn)-cosine);
prove_zero("period sine",sine*cos(full_turn)+cosine*sin(full_turn)-sine);
prove_components("closure",symcompose(coordinates,t,full_turn)-initial_state);

% Recover h from X and recover Y from the i,j,k coefficients of Q.
% Any positive return to Q(0) therefore has h=3 and sin(t)=0.
% Then cos(t)=h-2+sin(t)=1, so the first possible positive return is 2*pi.
symbolic recovered_x = coordinates(2);
symbolic recovered_y = (3*coordinates(3)+4*coordinates(4))/5;
prove_zero("return determines h",2*h*(recovered_x-symexact("7/2"))-1);
prove_zero("return determines sine",recovered_x+recovered_y-3-sine);
display("PERIOD least positive return 2*pi from component recovery and exact closure");

% Verify the state Jacobian as a polynomial identity for arbitrary q and v.
% The real coordinate q0 is free, even though Q(t) has real part zero.
syms q0 qi qj qk v0 vi vj vk real;
symbolic_element q = symfromcomponents([q0;qi;qj;qk],H);
symbolic_element v = symfromcomponents([v0;vi;vj;vk],H);
symbolic_element field = A+B*q+C*(q*q)+D*((q*q)*q);
symbolic_matrix J = symjacobian(symode(field,[q0;qi;qj;qk],t));
% In the product rule, each differentiated factor stays in its own slot.
symbolic_element ds = v*q+q*v;
symbolic_element action = B*v+C*ds+D*(ds*q+(q*q)*v);
symbolic_matrix discrepancy = symcomponents(action)-J*[v0;vi;vj;vk];
% The discrepancy is linear in v. Its four coefficients give all 16 entries.
prove_components("Jacobian column 1",symdiff(discrepancy,v0));
prove_components("Jacobian column i",symdiff(discrepancy,vi));
prove_components("Jacobian column j",symdiff(discrepancy,vj));
prove_components("Jacobian column k",symdiff(discrepancy,vk));


% Reverse one genuinely order-sensitive product and test an exact witness.
symbolic_element wrong_F = A+Q*B+C*(Q*Q)+D*((Q*Q)*Q);
symbolic_matrix witness = symcompose(symcomponents(dQ-wrong_F),t,symexact(0));
string wrong_order = symzero(witness(2));
display("PROOF altered product order is zero at witness",wrong_order);
require_status(wrong_order,"disproved");
display("EVIDENCE exact residual, exact initial state, period and all 16 state Jacobian entries");
display("PASS EXACT cubic trigonometric");
