% Exact verification of the component identities for the quaternion sine ODE.
% The numerical resonance and a first return are independent questions.
clear;

algebra H = builtin_algebra("quaternion");
syms x y u v scale rho theta radius ybranch gbranch real;

function void require_proved(string status) {
    if (status=="unknown") {
        display("INCOMPLETE quaternion sine");
    } else if (status!="proved") {
        display("FAIL quaternion sine");
    }
    assert(status=="proved");
}

function void prove_scalar(string label, symbolic residual) {
    string status = symzero(residual);
    display("PROOF", label, status);
    require_proved(status);
}

function void prove_component(string label, string component, symbolic residual) {
    string status = symzero(residual);
    display("PROOF", label, component, status);
    require_proved(status);
}

function void prove_hamilton(string label, symbolic_matrix residual) {
    prove_component(label, "1", residual(1));
    prove_component(label, "i", residual(2));
    prove_component(label, "j", residual(3));
    prove_component(label, "k", residual(4));
}

symbolic one_exact = symexact("1");
symbolic zero_exact = symexact("0");
symbolic pi_exact = symexact("pi");
symbolic root_two = sqrt(symexact("2"));
symbolic root_three = sqrt(symexact("3"));
one = symfromcomponents(symexact([1;0;0;0]), H);
I = symfromcomponents([0;1/root_three;1/root_three;1/root_three], H);
J = symfromcomponents([0;1/root_two;-1/root_two;0], H);
symbolic root_six = root_two*root_three;
K = symfromcomponents([0;1/root_six;1/root_six;-2/root_six], H);

display("Quaternion sine | exact Hamilton components (1, i, j, k)");
prove_scalar("radical sqrt(2)", root_two^2-2);
prove_scalar("radical sqrt(3)", root_three^2-3);
prove_hamilton("basis I squared", symcomponents(I*I+one));
prove_hamilton("basis J squared", symcomponents(J*J+one));
prove_hamilton("basis K squared", symcomponents(K*K+one));
prove_hamilton("basis I J", symcomponents(I*J-K));
prove_hamilton("basis I K", symcomponents(I*K+J));
prove_hamilton("basis J K", symcomponents(J*K-I));
prove_hamilton("basis I J anticommutator", symcomponents(I*J+J*I));
prove_hamilton("basis I K anticommutator", symcomponents(I*K+K*I));
prove_hamilton("basis J K anticommutator", symcomponents(J*K+K*J));

% Pure imaginary h, with its norm tied to the real Hamilton coefficients.
h = y*I+u*J+v*K;
q = x*one+h;
symbolic r_squared = y^2+u^2+v^2;
symbolic r = sqrt(r_squared);
prove_hamilton("imaginary square", symcomponents(h*h+r_squared*one));
prove_scalar("principal radius squared", r^2-r_squared);

% The entire power series S(scale)=sin(scale*q), C(scale)=cos(scale*q)
% satisfies S'=q*C, C'=-q*S with S(0)=0 and C(0)=1. Verify the same
% initial-value problem for the proposed expressions. Uniqueness of this
% real linear system certifies the formula without evaluating formal sin(q).
% Prove both Hamilton products for independent scalar coefficients and
% both scalar differential equations with rho as a formal real parameter.
% The branch r>0 permits specialization rho=r because r^2=r_squared.
syms sa sb ca cb real;
trial_sine_family = sa*one+sb*h;
trial_cosine_family = ca*one+cb*h;
prove_hamilton("analytic sine multiplication", symcomponents(q*trial_cosine_family
    - ((x*ca-r_squared*cb)*one+(x*cb+ca)*h)));
prove_hamilton("analytic cosine multiplication", symcomponents((-q)*trial_sine_family
    - ((-x*sa+r_squared*sb)*one+(-x*sb-sa)*h)));

symbolic cosh_scale = cosh(scale*rho);
symbolic sinh_scale = sinh(scale*rho)/rho;
symbolic sine_scalar = sin(scale*x)*cosh_scale;
symbolic sine_imaginary = cos(scale*x)*sinh_scale;
symbolic cosine_scalar = cos(scale*x)*cosh_scale;
symbolic cosine_imaginary = -sin(scale*x)*sinh_scale;
prove_scalar("analytic sine scalar derivative", symdiff(sine_scalar,scale)-(x*cosine_scalar-rho^2*cosine_imaginary));
prove_scalar("analytic sine imaginary derivative", symdiff(sine_imaginary,scale)-(x*cosine_imaginary+cosine_scalar));
prove_scalar("analytic cosine scalar derivative", symdiff(cosine_scalar,scale)-(-x*sine_scalar+rho^2*sine_imaginary));
prove_scalar("analytic cosine imaginary derivative", symdiff(cosine_imaginary,scale)-(-x*sine_imaginary-sine_scalar));
sine_family = sine_scalar*one+sine_imaginary*h;
cosine_family = cosine_scalar*one+cosine_imaginary*h;
symbolic_matrix sine_coordinates = symcomponents(sine_family);
symbolic_matrix cosine_coordinates = symcomponents(cosine_family);
prove_hamilton("analytic sine initial", symcompose(sine_coordinates,scale,zero_exact));
prove_hamilton("analytic cosine initial", symcompose(cosine_coordinates,scale,zero_exact)-symcomponents(one));

symbolic alpha = sin(x)*cosh(r);
symbolic beta = cos(x)*sinh(r)/r;
sine_q = alpha*one+beta*h;
prove_hamilton("sine decomposition",
    symcompose(sine_coordinates,[scale;rho],[one_exact;r])-symcomponents(sine_q));

% On the real branch r=0 implies h=0. Because sinh is differentiable and
% sinh(0)=0, the limit of sinh(r)/r is its derivative at zero, hence one.
% The kernel therefore extends continuously with beta=cos(x), and the
% rotated imaginary term vanishes. Check the exact scalar initial problem.
prove_scalar("real continuation sinh at zero", symcompose(sinh(scale),scale,zero_exact));
prove_scalar("real continuation sinh slope", symcompose(symdiff(sinh(scale),scale),scale,zero_exact)-1);
prove_scalar("real continuation cosh at zero", symcompose(cosh(scale),scale,zero_exact)-1);
symbolic real_sine = sin(scale*x);
symbolic real_cosine = cos(scale*x);
prove_scalar("real continuation sine derivative", symdiff(real_sine,scale)-x*real_cosine);
prove_scalar("real continuation cosine derivative", symdiff(real_cosine,scale)+x*real_sine);
prove_scalar("real continuation sine initial", symcompose(real_sine,scale,zero_exact));
prove_scalar("real continuation cosine initial", symcompose(real_cosine,scale,zero_exact)-1);
prove_scalar("real continuation value", symcompose(real_sine,scale,one_exact)-sin(x));

% With scalar a and b, the following identity holds before any analytical
% substitution, so it also applies to the nonsingular real continuation.
syms a b real;
symbolic f = -pi_exact+x+x*a-r_squared*b;
symbolic g = 1+a+x*b;
trial_sine = a*one+b*h;
inner = (-pi_exact)*one+q+trial_sine*q;
candidate = (-g*y)*one+f*I+(-g*v)*J+(g*u)*K;
prove_hamilton("formal rhs", symcomponents(I*inner-candidate));
symbolic sine_f = -pi_exact+x+x*alpha-r_squared*beta;
symbolic sine_g = 1+alpha+x*beta;
actual_rhs = I*((-pi_exact)*one+q+sine_q*q);
coordinate_rhs = (-sine_g*y)*one+sine_f*I+(-sine_g*v)*J+(sine_g*u)*K;
prove_hamilton("rhs", symcomponents(actual_rhs-coordinate_rhs));

% Check the full state Jacobian in the original Hamilton basis. Here the
% three imaginary coordinates vary freely on the branch norm_h > 0.
syms qi qj qk dx di dj dk t real;
h_state = symfromcomponents([0;qi;qj;qk],H);
state = x*one+h_state;
symbolic norm_h = sqrt(qi^2+qj^2+qk^2);
symbolic radial = sinh(norm_h)/norm_h;
symbolic beta_h = cos(x)*radial;
sine_state = (sin(x)*cosh(norm_h))*one+beta_h*h_state;
field = I*((-pi_exact)*one+state+sine_state*state);
symbolic_matrix jac = symjacobian(symode(field,[x;qi;qj;qk],t));

% In direction d=dx+w the radius changes by <h_state,w>/norm_h. Differentiate
% both scalar kernels, then keep the factors of sin(q)*q in their own slots.
w = symfromcomponents([0;di;dj;dk],H);
direction = dx*one+w;
symbolic dr = (qi*di+qj*dj+qk*dk)/norm_h;
symbolic da = cos(x)*cosh(norm_h)*dx+sin(x)*sinh(norm_h)*dr;
symbolic db = -sin(x)*radial*dx+cos(x)*(cosh(norm_h)-radial)*dr/norm_h;
ds = da*one+db*h_state+beta_h*w;
action = I*(direction+ds*state+sine_state*direction);
symbolic_matrix discrepancy = symcomponents(action)-jac*[dx;di;dj;dk];
prove_hamilton("Jacobian column 1",symdiff(discrepancy,dx));
prove_hamilton("Jacobian column i",symdiff(discrepancy,di));
prove_hamilton("Jacobian column j",symdiff(discrepancy,dj));
prove_hamilton("Jacobian column k",symdiff(discrepancy,dk));

% At a real state x, avoid the removable 0/0. Differentiate the exact
% restrictions to x+s and to x+s*e for e=i,j,k. On each imaginary line
% sin(x+s*e)=sin(x)*cosh(s)+cos(x)*sinh(s)*e. Keep w formal and substitute
% each unit vector only after differentiation with respect to s (=scale).
symbolic slope = 1+sin(x)+x*cos(x);
axis_rhs = I*((-pi_exact+x+x*sin(x))*one);
prove_hamilton("Real Jacobian column 1",symdiff(symcomponents(axis_rhs),x)-symcomponents(slope*I));
line_state = x*one+scale*w;
line_sine = (sin(x)*cosh(scale))*one+(cos(x)*sinh(scale))*w;
line_rhs = I*((-pi_exact)*one+line_state+line_sine*line_state);
symbolic_matrix line_derivative = symcompose(symdiff(symcomponents(line_rhs),scale),scale,zero_exact);
symbolic_matrix line_check = line_derivative-symcomponents(slope*(I*w));
prove_hamilton("Real Jacobian column i",symcompose(line_check,[di;dj;dk],symexact([1;0;0])));
prove_hamilton("Real Jacobian column j",symcompose(line_check,[di;dj;dk],symexact([0;1;0])));
prove_hamilton("Real Jacobian column k",symcompose(line_check,[di;dj;dk],symexact([0;0;1])));
display("EVIDENCE all 16 state Jacobian entries for r>0 and separately on the real axis");

% Reject a change to the multiplication order with an exact witness. At
% x=y=v=0 and u=1, sin(q)=sinh(1)*J and g=1, independent of beta.
symbolic_matrix wrong = symcomponents(inner*I-candidate);
symbolic witness = symcompose(wrong(2),[x;y;u;v;a;b],[0;0;1;0;0;sinh(one_exact)]);
string negative_status = symzero(witness);
display("PROOF negative product order",negative_status);
assert(negative_status == "disproved");

% Differentiate in state coordinates, then substitute the derived rates.
symbolic radius_invariant = u^2+v^2;
symbolic u_rate = -g*v;
symbolic v_rate = g*u;
prove_scalar("invariant", symdiff(radius_invariant,u)*u_rate+symdiff(radius_invariant,v)*v_rate);
symbolic norm_circle = (radius*cos(theta))^2+(radius*sin(theta))^2;
prove_scalar("angle circle norm", norm_circle-radius^2);
prove_scalar("angle u tangent", symdiff(radius*cos(theta),theta)+radius*sin(theta));
prove_scalar("angle v tangent", symdiff(radius*sin(theta),theta)-radius*cos(theta));
prove_scalar("angle rate numerator", u*v_rate-v*u_rate-g*radius_invariant);
display("CONDITION angle | R>0 | the angular rate is G when u^2+v^2=R^2");

% Keep the initial x0 and radius formal, rather than asserting that an
% exact global orbit follows from the independently fitted decimals.
syms x_initial real;
symbolic_matrix initial_state = symcompose(symcomponents(q),[x;y;u;v],[x_initial;0;radius;0]);
prove_hamilton("initial", initial_state-[x_initial;radius/root_two;-radius/root_two;0]);

% On the upper branch Y>0 and G!=0, the two integrands are regular.
% Symbolic cancellation gives the chain rule on this domain only.
symbolic time_integrand = -1/(gbranch*ybranch);
symbolic phase_integrand = -1/ybranch;
symbolic x_rate = -gbranch*ybranch;
prove_scalar("quadrature time chain", time_integrand*x_rate-1);
prove_scalar("quadrature phase chain", phase_integrand*x_rate-gbranch);
display("CONDITION quadrature | Y>0 and G!=0 | branch existence is unproved");
display("CONDITION sine | principal real r>0, plus separately proved r=0 continuation");
display("EVIDENCE exact symbolic component, differential and initial identities in Studio");
display("NUMERICAL ONLY resonance and three-circuit closure");
display("UNPROVED global branch existence, non-vanishing of P(zeta), exact return period");
display("PASS EXACT quaternion sine");
