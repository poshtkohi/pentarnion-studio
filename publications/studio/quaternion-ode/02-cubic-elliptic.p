% A left-coefficient Hamilton cubic with an elliptic orbit.
% Start with an empty workspace and close figures from any preceding run.
clc;
clear;
close("all");

% Write the paper's elliptic cubic in the same left-coefficient form as
% the trigonometric benchmark. The units belong to the Hamilton algebra H.
algebra H = builtin_algebra("quaternion");
element<H> A = -24*i - 10*j;
element<H> B = 26*i;
element<H> C = -3*i;
element<H> D = i;
% At v = 0 the Jacobi functions give sn = 0 and cn = dn = 1, so r = c.
real elliptic_b = 1.0/8.0;
real elliptic_c = (1.0+sqrt(26.0))/25.0;
real elliptic_d = elliptic_c-elliptic_b;
element<H> initial = 1.0 + (sqrt(2.0*elliptic_d)*(1.0+elliptic_c)/elliptic_c)*i
    + ((3.0*elliptic_c-1.0)/(10.0*elliptic_c))*k;

% Pass A, B, C and D explicitly to the native right-hand side.
native ode cubic(t, element<H> q; element<H> A, element<H> B, element<H> C, element<H> D) {
    q' = A + B*q + C*(q*q) + D*((q*q)*q);
}

% Column 1 contains the physical times. Columns 2 through 5 contain the
% Hamilton coordinates obtained by inverting the paper's time map t(v).
% The endpoint is the analytic period 4[a K(m)+L E(m)]/omega.
matrix reference_table = readmatrix("reference/elliptic-reference.csv");
matrix report_times = reference_table(:,1);
real period = report_times(end);
assert(abs(period-0.27537051156579965) < 1e-16);
% Evaluate both adaptive solves at the same times used by the reference.
real run_rtol = 1e-9;
real run_atol = 1e-11;
real tight_rtol = 1e-12;
real tight_atol = 1e-14;
% CVODES requests the state Jacobian computed by forward-mode differentiation.
solution first_run = odesolve(cubic, q=initial, A=A, B=B, C=C, D=D,
    t0=0.0, t1=period, output_times=report_times,
    method="bdf", jacobian="analytic", rtol=run_rtol, atol=run_atol);
solution tight_run = odesolve(cubic, q=initial, A=A, B=B, C=C, D=D,
    t0=0.0, t1=period, output_times=report_times,
    method="bdf", jacobian="analytic", rtol=tight_rtol, atol=tight_atol);

record standard_stats = odestats(first_run);
record tight_stats = odestats(tight_run);
assert(standard_stats.method == "bdf" && standard_stats.jacobian == "analytic" && standard_stats.jacobian_evaluations > 0);
assert(tight_stats.method == "bdf" && tight_stats.jacobian == "analytic" && tight_stats.jacobian_evaluations > 0);
display("BDF Jacobian calls", "standard", standard_stats.jacobian_evaluations,
    "tighter", tight_stats.jacobian_evaluations);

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

function void report_run(string label, real relative_tolerance, real absolute_tolerance,
                         real period, matrix samples, matrix error_values, real closure) {
    display(label, "method", "bdf", "rtol", relative_tolerance, "atol", absolute_tolerance);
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
matrix reference_values = reference_table(:,2:5);

% Ask for derivatives of the declared ODE at the reference states. This
% separate check does not count towards the integrators' Jacobian calls.
record problem = options(model=cubic, parameters=options(A=A,B=B,C=C,D=D));
options fixed = options(parameters=problem.parameters,method="analytic");
real jacobian_error = 0.0;
% Take every tenth reference state at t = m*T/24, m = 0,...,23.
% Physical time is uniform on this grid, but the elliptic amplitude is not.
matrix checks = zeros(24,2);
for (phase = 1:24) {
    integer n = 1 + 10*(phase-1);
    element<H> point = reference_values(n,1)*H.one + reference_values(n,2)*H.i
        + reference_values(n,3)*H.j + reference_values(n,4)*H.k;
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
writematrix(checks,"elliptic-jacobian.csv",options(header="time,max_abs_entry_error"));

% Panel (a) shows the orbit. Panels (b) and (c) overlay the tighter solve
% with reference circles. Panel (d) shows both runs' errors.
figure(30, "Name", "Cubic elliptic orbit", "NumberTitle", "off");
subplot(2,2,1);
orbit_panel(tighter);
title("(a) Imaginary-coordinate projection");
subplot(2,2,2);
comparison_panel(times, tighter(:,1), tighter(:,2), reference_values(:,1), reference_values(:,2));
title("(b)$\\;\\textcolor{#1a579e}{q_0}\\;$and$\\;\\textcolor{#c24a1f}{q_i}$");
caption("BDF curves and analytic samples (circles)");
subplot(2,2,3);
comparison_panel(times, tighter(:,3), tighter(:,4), reference_values(:,3), reference_values(:,4));
title("(c)$\\;\\textcolor{#1a579e}{q_j}\\;$and$\\;\\textcolor{#c24a1f}{q_k}$");
subplot(2,2,4);
error_panel(times, standard_error, tighter_error, 1e-16);
exportgraphics("figures/quaternion-cubic-elliptic.png", options(width_cm=20.0, height_cm=13.8, dpi=300,
    layout="compact", overwrite=1, create_directory=1));
