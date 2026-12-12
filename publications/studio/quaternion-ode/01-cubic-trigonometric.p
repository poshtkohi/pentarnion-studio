% Section 4.1. A left-coefficient Hamilton cubic with a trigonometric orbit.
% Start with an empty workspace and close figures from any preceding run.
clc;
clear;
close("all");

% In a typed element<H> declaration, i, j and k are the Hamilton basis units.
% A, B, C and D are the four rows of the paper's coefficient matrix.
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

% Both solves return the same 241 times over one period. The solver chooses
% its internal steps adaptively. The second solve checks tolerance sensitivity.
real period = 2.0*acos(-1.0);
matrix report_times = transpose(linspace(0.0,period,241));
real run_rtol = 1e-9;
real run_atol = 1e-11;
real tight_rtol = 1e-12;
real tight_atol = 1e-14;
solution first_run = odesolve(cubic, q=initial, A=A, B=B, C=C, D=D,
    t0=0.0, t1=period, output_times=report_times,
    method="erk", rtol=run_rtol, atol=run_atol);
solution tight_run = odesolve(cubic, q=initial, A=A, B=B, C=C, D=D,
    t0=0.0, t1=period, output_times=report_times,
    method="erk", rtol=tight_rtol, atol=tight_atol);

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

function void report_run(string label, real relative_tolerance, real absolute_tolerance,
                         real period, matrix samples, matrix error_values, real closure) {
    display(label, "method", "erk", "rtol", relative_tolerance, "atol", absolute_tolerance);
    display(label, "comparison points", size(samples,1), "reference period", period);
    display(label, "maximum Euclidean error", maximum_value(error_values), "closure error", closure);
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
    real vertical_step = max(0.012*span, 1e-8*max(1.0, scale));
    real horizontal_step = 0.008*(t(end)-t(1));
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

function void error_panel(matrix times, matrix ordinary_error, matrix tight_error, real error_floor) {
    % A floor gives the exactly matched initial conditions a finite log coordinate.
    plot(times, log10(ordinary_error + error_floor));
    hold("on");
    plot(times, log10(tight_error + error_floor));
    hold("off");
    plotstyle(options(font_family="serif", font_size=11, line_width=1.65,
        colors=[0.10,0.34,0.62; 0.05,0.48,0.38], context_visible=false, title_near_axes=true));
    xlim([times(1),times(end)]);
    legend("Standard", "Tighter", options(location="southeast", columns=1, font_size=9, box=1));
    title("(d) Euclidean error");
    xlabel("$t$");
    ylabel("$\\log_{10}(\\|q-q_{ref}\\|_2+10^{-16})$");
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

matrix times = reshape(tight_run.t, numel(tight_run.t), 1);
assert(numel(times) == 241);
assert(times == reshape(report_times,numel(report_times),1));
assert(times == reshape(first_run.t,numel(first_run.t),1));
% Assemble all four Hamilton coordinates in their declared order.
matrix standard = [reshape(coeff(first_run.q,0),241,1), reshape(coeff(first_run.q,1),241,1),
    reshape(coeff(first_run.q,2),241,1), reshape(coeff(first_run.q,3),241,1)];
matrix tighter = [reshape(coeff(tight_run.q,0),241,1), reshape(coeff(tight_run.q,1),241,1),
    reshape(coeff(tight_run.q,2),241,1), reshape(coeff(tight_run.q,3),241,1)];
matrix reference_values = trigonometric_reference(times);
% Compare all four coordinates at each output time. Closure separately
% measures the distance from the last computed point back to q(0).
matrix standard_error = euclidean_error(standard, reference_values);
matrix tighter_error = euclidean_error(tighter, reference_values);
real standard_closure = algebra_norm(first_run.q(end)-initial);
real tighter_closure = algebra_norm(tight_run.q(end)-initial);
assert(standard_error(1) < 1e-12);
assert(maximum_value(tighter_error) < maximum_value(standard_error));
report_run("Standard", run_rtol, run_atol, period, standard, standard_error, standard_closure);
report_run("Tighter", tight_rtol, tight_atol, period, tighter, tighter_error, tighter_closure);
display("Maximum absolute real component", "standard", maximum_value(abs(standard(:,1))),
    "tighter", maximum_value(abs(tighter(:,1))));

% Panel (a) shows the orbit. Panels (b) and (c) overlay the tighter solve
% with reference circles. Panel (d) shows both runs' errors.
figure(30, "Name", "Cubic trigonometric orbit", "NumberTitle", "off");
subplot(2,2,1);
orbit_panel(tighter);
title("(a) Hamilton orbit");
subplot(2,2,2);
comparison_panel(times, tighter(:,1), tighter(:,2), reference_values(:,1), reference_values(:,2));
title("(b)$\\;\\textcolor{#1a579e}{q_0}\\;$and$\\;\\textcolor{#c24a1f}{q_i}$");
caption("Studio: lines   |   Analytic reference: circles");
subplot(2,2,3);
comparison_panel(times, tighter(:,3), tighter(:,4), reference_values(:,3), reference_values(:,4));
title("(c)$\\;\\textcolor{#1a579e}{q_j}\\;$and$\\;\\textcolor{#c24a1f}{q_k}$");
subplot(2,2,4);
error_panel(times, standard_error, tighter_error, 1e-16);
exportgraphics("figures/quaternion-cubic-trigonometric.png", options(width_cm=21.6, height_cm=14.7, dpi=300,
    layout="compact", overwrite=1, create_directory=1));
