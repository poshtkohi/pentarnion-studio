% Exact verification of the elliptic Hamilton cubic without numerical samples.
% rho26, alpha and beta represent the positive roots of 26, 2*d and 2*L.
clear;
algebra H = builtin_algebra("quaternion");
syms s e n r rho26 alpha beta Kcomplete Ecomplete real;

symbolic a = (1-rho26)/25;
symbolic b = symexact("1/8");
symbolic c = (1+rho26)/25;
symbolic L = c-a;
symbolic d = c-b;
% Since rho26^2=26, (c-b)/(c-a) = 1/2 - 17*rho26/416.
symbolic m = symexact("1/2")-17*rho26/416;
symbolic omega = 5*beta;

% All generators hold on the positive-real branch of the stated curve.
symbolic_matrix variables = [r;beta;alpha;n;e;rho26;s];
symbolic_matrix relations = [
    r-c+d*s^2;
    beta^2-2*L;
    alpha^2-2*d;
    n^2-1+m*s^2;
    e^2+s^2-1;
    rho26^2-26
];

function string checked_remainder(symbolic expression, symbolic_matrix variables,
                                  symbolic_matrix relations) {
    record certificate = sympoly("reduce",expression,variables,options(rhs=relations,order="lex"));
    if (certificate.has_value!=1 || certificate.execution!="completed" ||
        certificate.verification!="algebraic_certificate_verified") {
        display("INCOMPLETE cubic elliptic",certificate.execution,certificate.verification);
        assert(false);
    }
    return symzero(certificate.value);
}

assert(checked_remainder(L*m-d,variables,relations)=="proved");
assert(checked_remainder(r-a-L*n^2,variables,relations)=="proved");
assert(checked_remainder((alpha*beta/2)^2-d*L,variables,relations)=="proved");
assert(checked_remainder(omega^2-50*L,variables,relations)=="proved");
assert(checked_remainder(r-b-d*e^2,variables,relations)=="proved");
assert(checked_remainder(n^2-(1-m)-m*e^2,variables,relations)=="proved");

% Q=P/r.  On the positive branch sqrt(d*L)=alpha*beta/2,
% sqrt(2*d)=alpha, sqrt(2*L)=beta and omega=sqrt(50*L)=5*beta.
symbolic p0 = r-5*alpha*beta*s*n/4;
symbolic pi = alpha*(1+r)*e;
symbolic pj = -d*beta*s*e*n;
symbolic pk = (3*r-1)/10;
symbolic_matrix numerator = [p0;pi;pj;pk];
symbolic_element P = symfromcomponents(numerator,H);

% Derivative along s'=e, e'=-s, n'=-m*s*e/n and r'=-2*d*s*e.
% Multiplying by n before forming the identity keeps the ring polynomial.
function symbolic n_dphi(symbolic value, symbolic s, symbolic e, symbolic n,
                        symbolic r, symbolic d, symbolic m) {
    return n*(e*diff(value,s)-s*diff(value,e)-2*d*s*e*diff(value,r))
        -m*s*e*diff(value,n);
}
symbolic_element n_Pprime = symfromcomponents([
    n_dphi(p0,s,e,n,r,d,m);
    n_dphi(pi,s,e,n,r,d,m);
    n_dphi(pj,s,e,n,r,d,m);
    n_dphi(pk,s,e,n,r,d,m)
],H);
symbolic n_rprime = -2*d*s*e*n;

% Hamilton coefficients on the left, with explicit cubic grouping.
symbolic_element A = symfromcomponents(symexactmatrix("[0;-24;-10;0]"),H);
symbolic_element B = symfromcomponents(symexactmatrix("[0;26;0;0]"),H);
symbolic_element C = symfromcomponents(symexactmatrix("[0;-3;0;0]"),H);
symbolic_element D = symfromcomponents(symexactmatrix("[0;1;0;0]"),H);
symbolic_element left = omega*(r*n_Pprime-n_rprime*P);
symbolic_element right = (r^3)*A+(r^2)*(B*P)+r*(C*(P*P))+D*((P*P)*P);
symbolic_matrix residual = symcomponents(left-right);
symbolic_matrix initial_numerator = symcompose(numerator,[s;e;n;r],[0;1;1;c]);
% This is c times the independently specified initial state.
symbolic_matrix prescribed = [c;alpha*(1+c);0;(3*c-1)/10];
symbolic_matrix initial_residual = initial_numerator-prescribed;

display("MODEL cubic elliptic");
display("BASIS Hamilton (1,i,j,k)");
function void require_status(string label,string status) {
    display(label,status);
    if (status=="unknown") {
        display("INCOMPLETE cubic elliptic");
    } else if (status!="proved") {
        display("FAIL cubic elliptic");
    }
    assert(status=="proved");
}
require_status("PROOF residual 1",checked_remainder(residual(1),variables,relations));
require_status("PROOF residual i",checked_remainder(residual(2),variables,relations));
require_status("PROOF residual j",checked_remainder(residual(3),variables,relations));
require_status("PROOF residual k",checked_remainder(residual(4),variables,relations));
require_status("PROOF initial 1",symzero(initial_residual(1)));
require_status("PROOF initial i",symzero(initial_residual(2)));
require_status("PROOF initial j",symzero(initial_residual(3)));
require_status("PROOF initial k",symzero(initial_residual(4)));

% A sign change in the original constant i-coefficient gives a nonzero
% physical residual already at phi=0. Normalize by c^3, which is positive.
symbolic_element wrong_A = symfromcomponents(symexactmatrix("[0;24;-10;0]"),H);
symbolic_matrix changed_residual = symcomponents(left-right-(r^3)*(wrong_A-A));
symbolic changed_initial = symcompose(changed_residual(2),[s;e;n;r],[0;1;1;c]);
symbolic negative_witness = simplify(changed_initial/c^3);
assert(checked_remainder(changed_initial+48*c^3,variables,relations)=="proved");
string negative = symzero(negative_witness);
assert(negative=="disproved");

% The defining polynomial is strictly increasing for x>0. Check its
% opposite signs at 5 and 6, so its positive root lies in that interval.
symbolic lower_root_sign = symcompose(relations(6),[rho26],symexactmatrix("[5]"));
symbolic upper_root_sign = symcompose(relations(6),[rho26],symexactmatrix("[6]"));
assert(symtruth(sympredicate("lt",lower_root_sign,0))=="true" &&
    symtruth(sympredicate("gt",upper_root_sign,0))=="true");
% These bounds give a<0<b<c, d>0, L>d and 0<m<1. The proved identities
% r=b+d*e^2 and n^2=1-m+m*e^2 then give r>=b>0 and n^2>=1-m>0.
% The positive roots make omega>0 and dt/dphi=r/(omega*n)>0.
display("DOMAIN exact root bracket 5<sqrt(26)<6");
display("DOMAIN b>0, 0<m<1, r>=b, n>0, omega>0, dt/dphi>0");
display("EVIDENCE exact ideal membership after clearing r^3 with the stated real branch");
display("PROOF negative changed constant i coefficient",negative);

% Both endpoints phi=0 and phi=2*pi have (s,e,n,r)=(0,1,1,c).
% Compose the exact trig values at 2*pi and check closure component by component.
% To be a return, q_k must equal its initial value, and 10*r*c times this
% difference equals r-c=-d*s^2, forcing s=0. At r=c the i component equals
% its initial value only if e=1, since alpha*(1+c)>0.
symbolic endpoint_s = symexact("sin(2*pi)");
symbolic endpoint_e = symexact("cos(2*pi)");
symbolic endpoint_n = sqrt(1-m*endpoint_s^2);
symbolic endpoint_r = c-d*endpoint_s^2;
assert(symzero(endpoint_s)=="proved" && symzero(endpoint_e-1)=="proved" &&
    symzero(endpoint_n-1)=="proved" && symzero(endpoint_r-c)=="proved");
symbolic_matrix endpoint_numerator = symcompose(numerator,[s;e;n;r],
    [endpoint_s;endpoint_e;endpoint_n;endpoint_r]);
symbolic_matrix closure = endpoint_numerator-initial_numerator;
require_status("PROOF closure 1",symzero(closure(1)));
require_status("PROOF closure i",symzero(closure(2)));
require_status("PROOF closure j",symzero(closure(3)));
require_status("PROOF closure k",symzero(closure(4)));
assert(symzero(10*c*pk-r*(3*c-1)-(r-c))=="proved");
assert(checked_remainder(r-c+d*s^2,variables,relations)=="proved");
assert(symzero(symcompose(pi,[r],[c])-alpha*(1+c)-alpha*(1+c)*(e-1))=="proved");
display("PROOF first positive return phi=2*pi","proved from the k and i components");

% r=a+L*n^2 gives the exact complete elliptic integral expression for T.
% Kcomplete=int_0^(pi/2) (1-m*sin(phi)^2)^(-1/2) dphi.
% Ecomplete=int_0^(pi/2) (1-m*sin(phi)^2)^(1/2) dphi.
symbolic period = 4*(a*Kcomplete+L*Ecomplete)/omega;
display("PERIOD exact: integral from 0 to 2*pi of r/(omega*n) dphi");
display("PERIOD identity, Kcomplete=K(m), Ecomplete=E(m)");
mathdisplay(period);
display("PASS cubic elliptic");
