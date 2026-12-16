% Section 4.1. A left-coefficient Hamilton cubic with a trigonometric orbit.
% Start with an empty workspace and close figures from any preceding run.
clc;
clear;
close("all");

% In a typed element<H> declaration, i, j and k are the Hamilton basis units.
% A, B, C and D are the constant left coefficients of the cubic.
algebra H = builtin_algebra("quaternion");
element<H> A = (3025 - 3035*i - 453*j + 821*k)/180;
element<H> B = (530 + 830*i + 402*j + 436*k)/180;
element<H> C = (140 - 220*i - 36*j + 52*k)/180;
element<H> D = (40 + 40*i + 24*j + 32*k)/180;
element<H> initial = (11/3)*i + (8/15)*j - (37/30)*k;

% Parameters after the semicolon are supplied by name to odesolve.
% Keep the quaternion coefficients on the left, as in the paper.
native ode cubic(t, element<H> q; element<H> A, element<H> B, element<H> C, element<H> D) {
    q' = A + B*q + C*(q*q) + D*((q*q)*q);
}

function matrix trigonometric_reference(matrix t) {
    % Evaluate the paper's exact trajectory at all requested times. Convert
    % its rotated y,z coordinates back to j,k. The real component is zero.
    matrix h = 2.0 + cos(t) - sin(t);
    matrix x = 3.5 + 0.5./h;
    matrix y = sin(t) - 0.5 - 0.5./h;
    matrix z = -cos(t) - 0.5*(cos(t)+sin(t))./h;
    return [zeros(numel(t),1), x, (3*y-4*z)/5, (4*y+3*z)/5];
}

function matrix euclidean_error(matrix numeric, matrix reference) {
    % Each row is one sample in the ordered Hamilton basis (1, i, j, k).
    matrix delta = numeric - reference;
    return sqrt(delta(:,1).*delta(:,1) + delta(:,2).*delta(:,2)
        + delta(:,3).*delta(:,3) + delta(:,4).*delta(:,4));
}

function real maximum_value(matrix values) {
    matrix largest = max(values(:));
    return largest(1);
}

% Differentiate by hand in direction h, keeping the factors in order.
% A is constant. The four basis directions give the columns of the Jacobian.
function matrix derivative_column(element<H> q, element<H> h,
                                  element<H> B, element<H> C, element<H> D) {
    element<H> ds = h*q + q*h;
    element<H> column = B*h + C*ds + D*(ds*q + (q*q)*h);
    return reshape(algebra_coefficients(column),4,1);
}

function void open_circle(real point_x, real point_y, real radius_x, real radius_y, matrix angle) {
    plot(point_x + radius_x*cos(angle), point_y + radius_y*sin(angle));
}

function void comparison_panel(matrix t, matrix first, matrix second, matrix first_ref,
                               matrix second_ref) {
    % Use the same two colours for the Studio traces and their reference symbols.
    matrix palette = [0.10,0.34,0.62; 0.76,0.29,0.12];
    plot(t, first);
    hold("on");
    plot(t, second);
    real scale = maximum_value(abs([first;second;first_ref;second_ref]));
    real span = maximum_value([first;second;first_ref;second_ref])
        + maximum_value(-[first;second;first_ref;second_ref]);
    real vertical_step = max(0.018*span, 1e-8*max(1.0, scale));
    real horizontal_step = 0.0105*(t(end)-t(1));
    matrix angle = linspace(0.0, 2.0*acos(-1.0), 17);
    % Keep markers away from the plot borders. Error evaluation still uses every point.
    for (sample_index = 13:24:229) {
        open_circle(t(sample_index), first_ref(sample_index), horizontal_step, vertical_step, angle);
        open_circle(t(sample_index), second_ref(sample_index), horizontal_step, vertical_step, angle);
    }
    hold("off");
    plotstyle(options(font_family="serif", font_size=11, line_width=1.6,
        colors=palette, legend_visible=false, context_visible=false, title_near_axes=true));
    xlim([t(1),t(end)]);
    xlabel("$t$");
    ylabel("Coefficient");
}

function void error_panel(matrix times, matrix errors) {
    % The offset keeps log10 finite at t=0, where the initial data coincide.
    matrix values = log10(errors + 1e-16);
    plot(times, values(:,1));
    hold("on");
    plot(times, values(:,2));
    hold("off");
    plotstyle(options(font_family="serif", font_size=11, line_width=1.65,
        colors=[0.10,0.34,0.62; 0.05,0.48,0.38], context_visible=false, title_near_axes=true));
    xlim([times(1),times(end)]);
    legend("Standard","Tighter", options(location="southeast", columns=1, font_size=9, box=1));
    title("(d) Euclidean error");
    xlabel("$t$");
    ylabel("$\\log_{10}(e_n+10^{-16})$");
}

function void orbit_panel(matrix samples) {
    plot3(samples(:,2), samples(:,3), samples(:,4));
    plotstyle(options(font_family="serif", font_size=11, line_width=1.8,
        colors=[0.10,0.34,0.62], legend_visible=false, context_visible=false));
    xlabel("$q_i$");
    ylabel("$q_j$");
    zlabel("$q_k$");
    figcamera(30, 1, options(azimuth=-48.0, elevation=25.0));
}

% Sample the analytical orbit once. The solvers choose their own internal steps.
real period = 2.0*acos(-1.0);
matrix report_times = transpose(linspace(0.0,period,241));
matrix times = reshape(report_times,241,1);
matrix reference_values = trigonometric_reference(times);

% Ask for derivatives of the declared ODE at the reference states. This
% separate check does not count towards the integrators' Jacobian calls.
record problem = options(model=cubic, parameters=options(A=A,B=B,C=C,D=D));
options fixed = options(parameters=problem.parameters,method="analytic");
real jacobian_error = 0.0;
% Every tenth sample gives 24 equally spaced phases without repeating 2*pi.
matrix checks = zeros(24,2);
for (phase = 1:24) {
    integer n = 1 + 10*(phase-1);
    element<H> point = reference_values(n,2)*H.i + reference_values(n,3)*H.j + reference_values(n,4)*H.k;
    matrix J = jacobian(problem.model,point,fixed);
    matrix expected = [derivative_column(point,H.one,B,C,D), derivative_column(point,H.i,B,C,D),
                       derivative_column(point,H.j,B,C,D), derivative_column(point,H.k,B,C,D)];
    assert(size(J,1) == 4 && size(J,2) == 4);
    real difference = maximum_value(abs(J - expected));
    assert(difference < 1e-12);
    checks(phase,:) = [times(n),difference];
    jacobian_error = max(jacobian_error,difference);
}
display("Maximum absolute Jacobian entry error at 24 reference states", jacobian_error);

% Integrate the same cubic twice with the implicit BDF method.
% The two rows of the results table correspond to the two tolerance pairs.
matrix results = zeros(2,7);
matrix error_curves = zeros(241,2);
matrix tighter = zeros(241,4);
for (trial = 1:2) {
    real run_rtol = 1e-9;
    real run_atol = 1e-11;
    if (trial == 2) {
        run_rtol = 1e-12;
        run_atol = 1e-14;
    }
    % "analytic" supplies Studio's forward-mode AD Jacobian to CVODES.
    solution ad_run = odesolve(cubic, q=initial, A=A, B=B, C=C, D=D,
        t0=0.0, t1=period, output_times=report_times,
        method="bdf", jacobian="analytic", rtol=run_rtol, atol=run_atol);

    assert(reshape(ad_run.t,241,1) == times);
    record stats = odestats(ad_run);
    assert(stats.method == "bdf" && stats.jacobian == "analytic");
    assert(stats.jacobian_evaluations > 0);

    % Compare each sample to Q(t). Check the return to the prescribed q(0)
    % separately, so rounding in the trigonometric formula at 2*pi is irrelevant.
    matrix samples = [reshape(coeff(ad_run.q,0),241,1), reshape(coeff(ad_run.q,1),241,1),
                      reshape(coeff(ad_run.q,2),241,1), reshape(coeff(ad_run.q,3),241,1)];
    matrix errors = euclidean_error(samples,reference_values);
    real peak = maximum_value(errors);
    real closure = algebra_norm(ad_run.q(end)-initial);
    assert(errors(1) < 1e-12);
    results(trial,:) = [run_rtol,run_atol,peak,closure,stats.steps,
                        stats.rhs_evaluations,stats.jacobian_evaluations];
    error_curves(:,trial) = errors;
    if (trial == 2) { tighter = samples; }
    display("BDF", "rtol", run_rtol, "atol", run_atol, "maximum error", peak,
        "return error", closure, "maximum absolute real component", maximum_value(abs(samples(:,1))));
    display("Steps", stats.steps, "integrator RHS calls", stats.rhs_evaluations,
        "Jacobian calls", stats.jacobian_evaluations);
}
assert(results(2,3) < results(1,3) && results(2,4) < results(1,4));
assert(results(1,3) < 1e-5 && results(2,3) < 1e-7);
writematrix(checks,"trigonometric-jacobian.csv",options(header="time,max_abs_entry_error"));
string header = "rtol,atol,max_error,return_error,steps,integrator_rhs_calls,jacobian_evaluations";
writematrix(results,"trigonometric-bdf.csv",options(header=header));

% Panels (a)-(c) show the tighter BDF solution with the generated Jacobian.
% Panel (d) compares the two tolerance settings.
figure(30, "Name", "Cubic trigonometric orbit", "NumberTitle", "off");
subplot(2,2,1);
orbit_panel(tighter);
title("(a) Hamilton orbit");
subplot(2,2,2);
comparison_panel(times, tighter(:,1), tighter(:,2), reference_values(:,1), reference_values(:,2));
title("(b)$\\;\\textcolor{#1a579e}{q_0}\\;$and$\\;\\textcolor{#c24a1f}{q_i}$");
caption("BDF curves and exact samples (circles)");
subplot(2,2,3);
comparison_panel(times, tighter(:,3), tighter(:,4), reference_values(:,3), reference_values(:,4));
title("(c)$\\;\\textcolor{#1a579e}{q_j}\\;$and$\\;\\textcolor{#c24a1f}{q_k}$");
subplot(2,2,4);
error_panel(times, error_curves);
exportgraphics("figures/quaternion-cubic-trigonometric.png", options(width_cm=20.0, height_cm=13.8, dpi=300,
    layout="compact", overwrite=1, create_directory=1));
