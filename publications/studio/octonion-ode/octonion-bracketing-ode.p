% Section 4.2. Moving one pair of brackets reverses an octonion orbit.
clc;
clear;
close("all");

algebra O = builtin_algebra("octonion");
element<O> initial = O.e3;

native ode left_grouped(t, element<O> x) {
    x' = (O.e1 * x) * O.e4;
}

native ode right_grouped(t, element<O> x) {
    x' = O.e1 * (x * O.e4);
}

% These products keep both derivatives in the e3,e6 plane. Changing the
% brackets reverses the derivative on each basis vector, so the same initial
% point travels around the unit circle in the opposite direction.
assert((O.e1 * O.e3) * O.e4 == O.e6);
assert((O.e1 * O.e6) * O.e4 == -O.e3);
assert(O.e1 * (O.e3 * O.e4) == -O.e6);
assert(O.e1 * (O.e6 * O.e4) == O.e3);

function matrix measure_orbit(matrix times, matrix samples, real orientation,
                              real period, integer quarter_index) {
    assert(size(times,1) == 241);
    assert(size(samples,1) == 241 && size(samples,2) == 8);
    assert(times(1) == 0.0 && times(end) == period);
    assert(abs(times(quarter_index) - period/4.0) < 1e-14);

    % Independent real reference: e3 and e6 are columns 4 and 7.
    matrix reference = zeros(241,8);
    reference(:,4) = cos(times);
    reference(:,7) = orientation*sin(times);

    % Compute each sample's Euclidean error, including the six zero
    % reference coordinates. Measure the return from the exact initial e3.
    matrix difference = samples-reference;
    matrix pointwise_error = sqrt(sum(difference.*difference,2));
    matrix maximum_error = max(pointwise_error);
    matrix return_vector = samples(end,:)-[0,0,0,1,0,0,0,0];
    real return_error = norm(return_vector);
    real quarter_x6 = samples(quarter_index,7);

    % Opposite signs distinguish the flows even though both return to e3.
    assert(orientation*quarter_x6 > 0.0);
    assert(abs(quarter_x6-orientation) < 1e-6);
    assert(maximum_error(1) < 1e-6 && return_error < 1e-6);
    return [maximum_error(1),return_error,quarter_x6];
}

function string csv_row(string grouping, real relative_tolerance,
                        real absolute_tolerance, matrix measurements) {
    return text.concat(grouping, ",",
        text.format_real(relative_tolerance,"general",4), ",",
        text.format_real(absolute_tolerance,"general",4), ",",
        text.format_real(measurements(1),"general",17), ",",
        text.format_real(measurements(2),"general",17), ",",
        text.format_real(measurements(3),"general",17));
}

% Both tolerances and bracketings use the same prescribed output times.
% The adaptive Runge–Kutta solver chooses its own internal steps.
real period = 2.0*acos(-1.0);
integer sample_count = 241;
integer quarter_index = 61;
matrix plot_times = transpose(linspace(0.0,period,sample_count));
matrix tolerances = [1e-9,1e-11; 1e-12,1e-14];
matrix left_tighter_x6 = zeros(sample_count,1);
matrix right_tighter_x6 = zeros(sample_count,1);
matrix maximum_errors = zeros(2,2);
string csv_header = "grouping,rtol,atol,max_error_8d,return_error_8d,x6_at_pi_over_2";
string newline = text.from_codepoint(10);
string csv_contents = text.concat(csv_header,newline);
display("Method", "erk", "Samples", sample_count, "Reference period", period);
display(csv_header);

for (tolerance_case = 1:2) {
    real relative_tolerance = tolerances(tolerance_case,1);
    real absolute_tolerance = tolerances(tolerance_case,2);
    solution left_run = odesolve(left_grouped, x=initial,
        t0=0.0, t1=period, output_times=plot_times, method="erk",
        rtol=relative_tolerance, atol=absolute_tolerance);
    solution right_run = odesolve(right_grouped, x=initial,
        t0=0.0, t1=period, output_times=plot_times, method="erk",
        rtol=relative_tolerance, atol=absolute_tolerance);
    matrix left_times = reshape(left_run.t,sample_count,1);
    matrix right_times = reshape(right_run.t,sample_count,1);
    assert(left_times == plot_times);
    assert(right_times == plot_times);

    % coeff uses zero-based basis indices. Assemble each history in e0,...,e7 order.
    matrix left_samples = [reshape(coeff(left_run.x,0),sample_count,1),
        reshape(coeff(left_run.x,1),sample_count,1), reshape(coeff(left_run.x,2),sample_count,1),
        reshape(coeff(left_run.x,3),sample_count,1), reshape(coeff(left_run.x,4),sample_count,1),
        reshape(coeff(left_run.x,5),sample_count,1), reshape(coeff(left_run.x,6),sample_count,1),
        reshape(coeff(left_run.x,7),sample_count,1)];
    matrix right_samples = [reshape(coeff(right_run.x,0),sample_count,1),
        reshape(coeff(right_run.x,1),sample_count,1), reshape(coeff(right_run.x,2),sample_count,1),
        reshape(coeff(right_run.x,3),sample_count,1), reshape(coeff(right_run.x,4),sample_count,1),
        reshape(coeff(right_run.x,5),sample_count,1), reshape(coeff(right_run.x,6),sample_count,1),
        reshape(coeff(right_run.x,7),sample_count,1)];

    matrix left_measurements = measure_orbit(left_times,left_samples,1.0,period,quarter_index);
    matrix right_measurements = measure_orbit(right_times,right_samples,-1.0,period,quarter_index);
    maximum_errors(tolerance_case,1) = left_measurements(1);
    maximum_errors(tolerance_case,2) = right_measurements(1);
    string left_line = csv_row("left_grouped",relative_tolerance,absolute_tolerance,left_measurements);
    string right_line = csv_row("right_grouped",relative_tolerance,absolute_tolerance,right_measurements);
    display(left_line);
    display(right_line);
    csv_contents = text.concat(csv_contents,left_line,newline,right_line,newline);

    if (tolerance_case == 2) {
        left_tighter_x6 = left_samples(:,7);
        right_tighter_x6 = right_samples(:,7);
    }
}

assert(maximum_errors(2,1) < maximum_errors(1,1));
assert(maximum_errors(2,2) < maximum_errors(1,2));
fs.write_text("octonion-errors.csv",csv_contents,true);

% Plot independent exact curves with sparse markers from the tighter solves.
% Each reference dash is sampled directly from -sin(t). Drawing it as a
% separate segment lets the right curve use dashes and the left stay solid.
figure(1, "Name", "Octonion bracketing", "NumberTitle", "off");
clf;
matrix exact_times = linspace(0.0, period, 721);
plot(exact_times, sin(exact_times));
hold("on");

integer dash_count = 32;
real dash_step = period/dash_count;
matrix first_dash = linspace(0.0, 0.33*dash_step, 9);
plot(first_dash, -sin(first_dash));
for (dash = 1:dash_count-1) {
    real dash_center = dash*dash_step;
    matrix dash_times = linspace(dash_center-0.33*dash_step, dash_center+0.33*dash_step, 16);
    plot(dash_times, -sin(dash_times));
}
matrix last_dash = linspace(period-0.34*dash_step, period, 9);
plot(last_dash, -sin(last_dash));

% Row 61 corresponds to t = pi/2. Skip 0, pi and 2*pi in this
% sparse subset so that markers do not cover one another at crossings.
matrix marker_rows = [16,31,46,61,76,91,106,136,151,166,181,196,211,226];
matrix circle_angle = linspace(0.0, period, 25);
real marker_dx = 0.0075*period;
real marker_dy = 0.043;
matrix left_color = [0.13,0.35,0.60];
matrix right_color = [0.72,0.29,0.13];
matrix curve_colors = zeros(2+dash_count+2*numel(marker_rows), 3);
curve_colors(1,:) = left_color;
for (series = 2:2+dash_count) {
    curve_colors(series,:) = right_color;
}
for (marker = 1:numel(marker_rows)) {
    real row = marker_rows(marker);
    real time = plot_times(row);
    real left_value = left_tighter_x6(row);
    real right_value = right_tighter_x6(row);
    plot(time+marker_dx*cos(circle_angle), left_value+marker_dy*sin(circle_angle));
    plot(time+marker_dx*[-1,0,1,0,-1], right_value+marker_dy*[0,1,0,-1,0]);
    integer color_row = dash_count+2*marker+1;
    curve_colors(color_row,:) = left_color;
    curve_colors(color_row+1,:) = right_color;
}
hold("off");

plotstyle(options(font_family="serif", font_size=11, line_width=1.75,
    colors=curve_colors, legend_visible=false, context_visible=false, title_near_axes=true));
xlim([0.0,period]);
ylim([-1.13,1.13]);
xlabel("$t$");
ylabel("$x_6$");
grid("on");
% Graphic key above the single panel. Each column pairs a labelled exact
% line with the matching open marker for the Studio solution.
title("$\\begin{array}{ll}\\textbf{Left:}\\;(e_1x)e_4 & \\qquad\\textbf{Right:}\\;e_1(xe_4) \\\\ \\textcolor{#215999}{\\text{━━}}\\;\\text{Exact}\\;+\\sin t\\quad\\textcolor{#215999}{\\text{○}}\\;\\text{Studio} & \\qquad\\textcolor{#b84a21}{\\text{━ ━}}\\;\\text{Exact}\\;-\\sin t\\quad\\textcolor{#b84a21}{\\text{◇}}\\;\\text{Studio}\\end{array}$");
exportgraphics("figures/octonion-bracketing.png", options(width_cm=15.0,
    height_cm=6.4, dpi=300, layout="compact", overwrite=1, create_directory=1));
