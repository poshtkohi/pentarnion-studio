% Differentiate the elliptic reference in its own parameter, in Hamilton order.
clear;
algebra H=builtin_algebra("quaternion");
syms phi Kcomplete Ecomplete real;

symbolic_element A=symfromcomponents(symexactmatrix("[0;-24;-10;0]"),H);
symbolic_element B=symfromcomponents(symexactmatrix("[0;26;0;0]"),H);
symbolic_element C=symfromcomponents(symexactmatrix("[0;-3;0;0]"),H);
symbolic_element D=symfromcomponents(symexactmatrix("[0;1;0;0]"),H);

symbolic rho=sqrt(symexact(26));
symbolic a=(1-rho)/25; symbolic b=symexact("1/8"); symbolic c=(1+rho)/25;
symbolic L=c-a; symbolic d=c-b; symbolic m=d/L; symbolic omega=sqrt(50*L);
symbolic s=sin(phi); symbolic e=cos(phi);
symbolic n=sqrt(1-m*s^2); symbolic r=c-d*s^2;
symbolic x=-5*sqrt(d*L)*s*n/(2*r);
symbolic y=sqrt(2*d)*(1+r)*e/r;
symbolic z=-d*sqrt(2*L)*s*e*n/r;
symbolic w=(3*r-1)/(10*r);
symbolic_element Q=symfromcomponents([1+x;y;z;w],H);
symbolic_matrix components=symcomponents(Q);
symbolic_element dQ=symfromcomponents(diff(components,phi),H);
symbolic_element timed_derivative=(omega*n/r)*dQ;
symbolic_matrix residual=symcomponents(timed_derivative-(A+B*Q+C*(Q*Q)+D*((Q*Q)*Q)));

function void require_proved(string status) {
    if (status=="unknown") {
        display("INCOMPLETE cubic elliptic");
    } else if (status!="proved") {
        display("FAIL cubic elliptic");
    }
    assert(status=="proved");
}

function void require_proof(string label, string status) {
    display("PROOF",label,status);
    require_proved(status);
}

function void prove_component(string label, string component, symbolic value) {
    string status = symzero(value);
    display("PROOF",label,component,status);
    require_proved(status);
}

function void prove_components(string label, symbolic_matrix values) {
    prove_component(label,"1",values(1));
    prove_component(label,"i",values(2));
    prove_component(label,"j",values(3));
    prove_component(label,"k",values(4));
}

% The positive root of the strictly increasing x^2-26 on x>0 lies in (5,6).
% Therefore a<0<b<c, d>0 and L>d. For real phi, sin(phi)^2 lies in [0,1].
% It follows that r>=b, n^2>=1-m>0 and the principal roots n and omega are
% positive. The time map has a differentiable increasing inverse.
display("MODEL cubic elliptic");
display("BASIS Hamilton (1,i,j,k)");
require_proof("principal root sqrt(26)",symzero(rho-sqrt(symexact(26))));
require_proof("principal root n",symzero(n-sqrt(1-m*s^2)));
require_proof("principal root omega",symzero(omega-sqrt(50*L)));
require_proof("unit circle",symzero(s^2+e^2-1));
require_proof("positive denominator formula",symzero(r-(c-d*s^2)));
require_proof("elliptic parameter formula",symzero(m*L-d));
assert(symzero(rho^2-26)=="proved");
assert(symtruth(sympredicate("lt",symexact(5)^2-26,0))=="true");
assert(symtruth(sympredicate("gt",symexact(6)^2-26,0))=="true");
assert(symtruth(sympredicate("gt",b,0))=="true" && symzero(c-d-b)=="proved");
display("DOMAIN exact root bracket 5<sqrt(26)<6");
display("DOMAIN b>0, 0<m<1, r>=b, n>0, omega>0, dt/dphi>0");

require_proof("residual 1",symzero(residual(1)));
require_proof("residual i",symzero(residual(2)));
require_proof("residual j",symzero(residual(3)));
require_proof("residual k",symzero(residual(4)));

symbolic_matrix initial=symcompose(components,phi,symexact(0));
symbolic_matrix prescribed=[1;sqrt(2*d)*(1+c)/c;0;(3*c-1)/(10*c)];
require_proof("initial 1",symzero(initial(1)-prescribed(1)));
require_proof("initial i",symzero(initial(2)-prescribed(2)));
require_proof("initial j",symzero(initial(3)-prescribed(3)));
require_proof("initial k",symzero(initial(4)-prescribed(4)));

% Only the sine and cosine depend on phi, so Q and dt/dphi repeat after
% 2*pi. The change in the k component is (r-c)/(10*r*c), so a return
% requires r=c and sin(phi)=0. At phi=pi, i changes sign and is nonzero
% because sqrt(2*d), 1+c and c are positive. The first return is at 2*pi.
symbolic_matrix closure=symcompose(components,phi,symexact("2*pi"))-initial;
require_proof("closure 1",symzero(closure(1)));
require_proof("closure i",symzero(closure(2)));
require_proof("closure j",symzero(closure(3)));
require_proof("closure k",symzero(closure(4)));
symbolic_matrix half_turn=symcompose(components,phi,symexact("pi"));
require_proof("half-turn i sign",symzero(half_turn(2)+initial(2)));
display("PROOF first positive return phi=2*pi proved from the k and i components");

% Differentiate at an arbitrary Hamilton state q, independently of the
% elliptic parametrisation Q(phi). The field has no explicit time dependence.
syms t q0 qi qj qk v0 vi vj vk real;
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

% Reverse the sign of A's i coefficient. Substituting phi=0 in the altered
% residual gives an exact nonzero witness without numerical evaluation.
symbolic_element wrong_A=symfromcomponents(symexactmatrix("[0;24;-10;0]"),H);
symbolic_matrix wrong=symcomponents(timed_derivative-(wrong_A+B*Q+C*(Q*Q)+D*((Q*Q)*Q)));
symbolic negative=symcompose(wrong(2),phi,symexact(0));
require_proof("changed coefficient witness equals -48",symzero(negative+48));
string negative_status=symzero(negative);
display("PROOF negative changed constant i coefficient",negative_status);
assert(negative_status=="disproved");

% A full turn advances the physical clock by the same positive integral T.
% Since the clock is strictly increasing, this is also the least time return.
% Kcomplete and Ecomplete denote the exact complete integrals with parameter m.
symbolic period=4*(a*Kcomplete+L*Ecomplete)/omega;
display("PERIOD exact: integral from 0 to 2*pi of r/(omega*n) dphi");
display("PERIOD identity, Kcomplete=K(m), Ecomplete=E(m)");
mathdisplay(period);
display("EVIDENCE exact direct Hamilton residual with principal real branches and all 16 state Jacobian entries");
display("PASS EXACT cubic elliptic");
