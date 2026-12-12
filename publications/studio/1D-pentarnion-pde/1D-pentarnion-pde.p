% 1D Pentarnion reaction–diffusion on a periodic interval.
%
% Run this file from the 1D Pentarnion PDE project. It solves the two bracketings,
% saves ten figures in figures/ and ten MP4 clips in movies/, each with a 1D- prefix.
% The styles-1d/ templates set the axes and colours and hide the automatic plot footer.
% Compact PNG layout removes excess blank space at subplot joins during export.
%
% The field is p(s,t) = w + xi + yj + zk + uℓ. The five real coordinates
% are indexed 0 through 4 in this order. The independent variables are
% position s and time t in seconds. η = 0 uses B(pp) and η = 1 uses (Bp)p.

use_algebra("A_gamma", gamma=1);
clear;
clc;
% All figure numbers below are created once after this reset.
close("all");

boolean write_mp4 = true;

% Budget for the two simulations, diagnostic arrays and movie frames.
parlimits(options(operations=90000000));

% The brackets are part of the model. At eta=0 the quadratic term is
% B*(p*p). At eta=1 it is (B*p)*p. Diffusion is the same in both runs.
% The PDE callback signature includes time and position even for this
% autonomous, spatially homogeneous reaction law.
native function pentarnion reaction(
    pentarnion p,
    real time,
    real position,
    pentarnion A,
    pentarnion B,
    real eta
) {
    return A*p + (1 - eta)*(B*(p*p)) + eta*((B*p)*p);
}

function record solver_settings(real length_of_domain, pentarnion A, pentarnion B, real eta) {
    % Save every ten RK4 steps. The record includes both time endpoints,
    % so t=100 is row 2001 in the stored field.
    return options(
        method = "fd",
        boundary = "periodic",
        integrator = "rk4",
        length = length_of_domain,
        diffusion = 0.1,
        t0 = 0,
        t1 = 120,
        time_step = 0.005,
        sample_step = 0.05,
        parameters = options(A=A, B=B, eta=eta),
        max_steps = 30000,
        max_reaction_evaluations = 16000000,
        max_wall_seconds = 600
    );
}

% Both bracketings use the identical mesh, time step and initial field.
% Check the initial spatial RMS and output cadence before rendering anything.
function record solve_endpoint(
    matrix spatial_nodes,
    pentarnionmatrix initial_field,
    real L,
    pentarnion A,
    pentarnion B,
    integer endpoint
) {
    if (endpoint == 0) {
        display("Solving η = 0, B(pp).");
    } else {
        display("Solving η = 1, (Bp)p.");
    }
    record settings = solver_settings(L, A, B, endpoint);
    record solution_field = pdesolve(reaction, spatial_nodes, initial_field, settings);

    % The three initial Fourier harmonics are orthogonal on this periodic grid.
    real initial_rms = sqrt((0.001^2 + 0.0007^2 + 0.0004^2)/2);
    assert(abs(solution_field.spatial_rms(1) - initial_rms) < 1e-13);
    assert(length(solution_field.t) == 2401);
    display("Mean spatial RMS over t = 100 to 120 s", mean(solution_field.spatial_rms(2001:end)));
    return solution_field;
}

% For c in {w,x,y,z,u}, the bar denotes the spatial mean and sigma_c the
% spatial RMS deviation of that coordinate. sigma_s is the total spatial RMS.
% The hat denotes a spatial Fourier coefficient and angle brackets its late-time
% average. For a return lag T, the measured difference is
% Delta p-bar = p-bar(t+T) - p-bar(t) for the five-coordinate spatial mean.
% Global diagnostics use all five coefficients. Late Fourier powers use
% the 41 snapshots t=100,100.5,...,120 at all 128 distinct spatial nodes.
% The periodic endpoint is duplicated only for display, never in a sum.
function matrix late_mode_power(pentarnionmatrix snapshots, matrix phase) {
    integer spatial_count = size(snapshots, 2);
    matrix mode_numbers = transpose(1:12);
    matrix angles = mode_numbers*phase;
    pentarnionmatrix spatial_means = mean(snapshots, 2);
    pentarnionmatrix centred = snapshots - spatial_means*ones(1, spatial_count);

    % Real sine and cosine projections avoid an auxiliary complex algebra.
    % Divide by N for the Fourier coefficient and sum its squared magnitude
    % over the five real coordinates. Each point is one positive mode.
    pentarnionmatrix cosine_part = (centred*transpose(cos(angles)))/spatial_count;
    pentarnionmatrix sine_part = (centred*transpose(sin(angles)))/spatial_count;
    matrix mode_power = norm2(cosine_part) + norm2(sine_part);
    return mean(mode_power, 1);
}

function matrix associator_rms(pentarnionmatrix samples, pentarnion B) {
    % The .* operators below multiply Pentarnion entries at matching grid sites. Each
    % cell is one space-time sample, and the parentheses select the word.
    pentarnionmatrix grouped_last = (B*samples).*samples;
    pentarnionmatrix grouped_first = B*(samples.*samples);
    pentarnionmatrix defect = grouped_last - grouped_first;
    return sqrt(mean(norm2(defect), 2));
}

function matrix recurrence_errors(pentarnionmatrix mean_signal) {
    % Hold the anchor window t=80..112 fixed for every lag. Row 1601 is
    % t=80 and row 2241 is t=112. Lag 60 is 3.00 units, lag 160 is 8.00.
    % Each error uses the Euclidean norm of all five mean coefficients.
    pentarnionmatrix anchor = mean_signal(1601:2241);
    matrix errors = zeros(1, 101);
    for (lag_samples = 60:160) {
        integer shifted_first = 1601 + lag_samples;
        integer shifted_last = 2241 + lag_samples;
        pentarnionmatrix difference = mean_signal(shifted_first:shifted_last) - anchor;
        matrix squared_error_mean = mean(norm2(difference));
        errors(lag_samples - 59) = sqrt(squared_error_mean(1));
    }
    return errors;
}

% Common colours identify the same two algebraic products on every panel.
function void compare_lines(
    matrix horizontal,
    matrix eta0_values,
    matrix eta1_values,
    string style_path
) {
    % The style supplies the physical axes, endpoint colours and legend.
    % Hold mode puts both reactions on the same axes and scale.
    loadplottemplate(style_path);
    plot(horizontal, eta0_values);
    plot(horizontal, eta1_values);
}

% The labels sit in the heading strip. Coloured values read in the same order
% as the plotted curves. The probe key gives positions and the profile key
% gives snapshot times. Both rows use the identical colours for each key.
function void label_probe_curves(integer component_index) {
    if (component_index == 0) {
        title(
            "$w(s,t)\\quad s=\\textcolor{#1A4F94}{0},\\,\\textcolor{#B84517}{5},\\,\\textcolor{#0A6E52}{10},\\,\\textcolor{#7D3D8A}{15}$",
            "Interpreter", "latex"
        );
    }
    if (component_index == 1) {
        title(
            "$x(s,t)\\quad s=\\textcolor{#1A4F94}{0},\\,\\textcolor{#B84517}{5},\\,\\textcolor{#0A6E52}{10},\\,\\textcolor{#7D3D8A}{15}$",
            "Interpreter", "latex"
        );
    }
    if (component_index == 2) {
        title(
            "$y(s,t)\\quad s=\\textcolor{#1A4F94}{0},\\,\\textcolor{#B84517}{5},\\,\\textcolor{#0A6E52}{10},\\,\\textcolor{#7D3D8A}{15}$",
            "Interpreter", "latex"
        );
    }
    if (component_index == 3) {
        title(
            "$z(s,t)\\quad s=\\textcolor{#1A4F94}{0},\\,\\textcolor{#B84517}{5},\\,\\textcolor{#0A6E52}{10},\\,\\textcolor{#7D3D8A}{15}$",
            "Interpreter", "latex"
        );
    }
    if (component_index == 4) {
        title(
            "$u(s,t)\\quad s=\\textcolor{#1A4F94}{0},\\,\\textcolor{#B84517}{5},\\,\\textcolor{#0A6E52}{10},\\,\\textcolor{#7D3D8A}{15}$",
            "Interpreter", "latex"
        );
    }
}

function void label_profile_curves(integer component_index) {
    if (component_index == 0) {
        title(
            "$w(s,t)\\quad t=\\textcolor{#1A4F94}{0},\\,\\textcolor{#B84517}{60},\\,\\textcolor{#0A6E52}{120}\\,\\mathrm{s}$",
            "Interpreter", "latex"
        );
    }
    if (component_index == 1) {
        title(
            "$x(s,t)\\quad t=\\textcolor{#1A4F94}{0},\\,\\textcolor{#B84517}{60},\\,\\textcolor{#0A6E52}{120}\\,\\mathrm{s}$",
            "Interpreter", "latex"
        );
    }
    if (component_index == 2) {
        title(
            "$y(s,t)\\quad t=\\textcolor{#1A4F94}{0},\\,\\textcolor{#B84517}{60},\\,\\textcolor{#0A6E52}{120}\\,\\mathrm{s}$",
            "Interpreter", "latex"
        );
    }
    if (component_index == 3) {
        title(
            "$z(s,t)\\quad t=\\textcolor{#1A4F94}{0},\\,\\textcolor{#B84517}{60},\\,\\textcolor{#0A6E52}{120}\\,\\mathrm{s}$",
            "Interpreter", "latex"
        );
    }
    if (component_index == 4) {
        title(
            "$u(s,t)\\quad t=\\textcolor{#1A4F94}{0},\\,\\textcolor{#B84517}{60},\\,\\textcolor{#0A6E52}{120}\\,\\mathrm{s}$",
            "Interpreter", "latex"
        );
    }
}

% All curves in a time-series panel share one range in their original units.
function void plot_time_series(matrix times, matrix traces) {
    for (trace_index = 1:size(traces, 2)) {
        plot(times, traces(:, trace_index));
    }
    matrix minima = min(min(traces));
    matrix maxima = max(max(traces));
    real lower = minima(1);
    real upper = maxima(1);
    real padding = 0.05*(upper - lower);
    if (padding == 0) {
        padding = 0.05*max(abs(lower), 1);
    }
    ylim([lower - padding, upper + padding]);
}

% Both rows use the same colour and spatial-profile scales. Each probe panel
% scales its ordinate to the four traces in that row.
function void draw_component_row(
    integer first_panel,
    matrix space,
    matrix field_times,
    matrix field_values,
    matrix probe_times,
    matrix probe_values,
    matrix profiles,
    integer component_index,
    string field_style,
    string probe_style,
    string profile_style
) {
    % Space runs horizontally and time increases vertically.
    subplot(2, 3, first_panel);
    imagesc(space, field_times, field_values);
    loadplottemplate(field_style);

    % Each column is a physical probe. The template turns hold on so the four
    % separate plot calls overlay their curves. The upper row carries the shared key.
    subplot(2, 3, first_panel + 1);
    loadplottemplate(probe_style);
    if (first_panel == 1) {
        label_probe_curves(component_index);
    }
    plot_time_series(probe_times, probe_values);

    % Each row is a snapshot. Returning to the first grid value at s=L closes
    % the periodic profile and avoids a gap at the right edge of the interval.
    subplot(2, 3, first_panel + 2);
    loadplottemplate(profile_style);
    if (first_panel == 1) {
        label_profile_curves(component_index);
    }
    plot(space, profiles(1, :));
    plot(space, profiles(2, :));
    plot(space, profiles(3, :));
}

% The coefficient statistics use all 128 distinct spatial nodes. In particular,
% the duplicate periodic endpoint used for plotting is excluded from these means.
% Each column of a coefficient field is a spatial location and each row is a time.
function matrix coefficient_log_rms(
    pentarnionmatrix field_samples,
    pentarnionmatrix field_means
) {
    % At t=0 the x and z coordinates are spatially constant. A floor of 1e-7
    % lets the logarithmic display include their zero deviations.
    matrix traces = zeros(size(field_samples, 1), 5);
    for (basis_index = 0:4) {
        matrix samples = coeff(field_samples, basis_index);
        matrix means = coeff(field_means, basis_index);
        matrix deviations = samples - means*ones(1, size(field_samples, 2));
        matrix component_rms = sqrt(mean(deviations .* deviations, 2));
        traces(:, basis_index + 1) = log10(max(component_rms, 1e-7));
    }
    return traces;
}

function matrix mean_coefficient_traces(pentarnionmatrix field_means) {
    matrix traces = zeros(size(field_means, 1), 5);
    for (basis_index = 0:4) {
        traces(:, basis_index + 1) = coeff(field_means, basis_index);
    }
    return traces;
}

% Render the ten paper figures from the two solutions on their common grid.
function void export_figures(
    realmatrix sample_times,
    pentarnionmatrix samples0,
    pentarnionmatrix samples1,
    pentarnionmatrix means0,
    pentarnionmatrix means1,
    realmatrix spread0,
    realmatrix spread1,
    matrix spatial_nodes,
    matrix phase,
    real pi,
    real L,
    pentarnion B
) {
    matrix diagnostic_times = sample_times(1:10:end);
    matrix late_power0 = late_mode_power(samples0(2001:10:end,:), phase);
    matrix late_power1 = late_mode_power(samples1(2001:10:end,:), phase);
    matrix defect0 = associator_rms(samples0(1:10:end,:), B);
    matrix defect1 = associator_rms(samples1(1:10:end,:), B);
    matrix lags = (60:160)*0.05;
    matrix recurrence0 = recurrence_errors(means0);
    matrix recurrence1 = recurrence_errors(means1);
    record diagnostic_export = options(width_cm=24, height_cm=14, dpi=180, layout="compact", overwrite=1);

    figure(11, "Name", "Bracketing and spatial coherence (γ = 1)", "NumberTitle", "off");
    subplot(2, 2, 1);
    compare_lines(
        sample_times, log10(spread0), log10(spread1),
        "styles-1d/diagnostic_spread.json"
    );
    subplot(2, 2, 2);
    compare_lines(
        diagnostic_times, defect0, defect1,
        "styles-1d/diagnostic_associator.json"
    );
    ylabel("$\\mathrm{RMS}_s([B,p,p])$", "Interpreter", "latex");
    subplot(2, 2, 3);
    compare_lines(
        1:12, log10(late_power0 + 1e-30), log10(late_power1 + 1e-30),
        "styles-1d/diagnostic_fourier.json"
    );
    ylabel("$\\log_{10}\\langle\\|\\hat{p}_m\\|^2\\rangle_t$", "Interpreter", "latex");
    subplot(2, 2, 4);
    compare_lines(
        lags, recurrence0, recurrence1,
        "styles-1d/diagnostic_return.json"
    );
    legend("off");
    title(
        "$\\gamma=1,\\quad \\eta=\\textcolor{#1A5E99}{0},\\,\\textcolor{#C24F1F}{1}$",
        "Interpreter", "latex"
    );
    ylabel("$\\mathrm{RMS}_t(\\Delta\\overline{p})$", "Interpreter", "latex");
    exportgraphics("figures/1D-endpoint_diagnostics.png", diagnostic_export);

    % The variational equation about a spatially uniform orbit shifts each
    % continuous Fourier growth rate by -nu*(2*pi*m/L)^2. The eta=0 intercept
    % is the finite-time ODE estimate from the report. At eta=1 the neutral
    % phase direction of the periodic ODE orbit has exponent zero. These are
    % linear predictions and are distinct from the measured nonlinear spectrum.
    matrix mode_ids = 0:8;
    matrix wave_numbers = (2*pi/L)*mode_ids;
    matrix diffusion_shift = 0.1*(wave_numbers.*wave_numbers);
    matrix predicted0 = 0.351317 - diffusion_shift;
    matrix predicted1 = -diffusion_shift;

    figure(12, "Name", "Fourier growth and mean of w", "NumberTitle", "off");
    subplot(1, 2, 1);
    compare_lines(
        mode_ids, predicted0, predicted1,
        "styles-1d/diagnostic_growth.json"
    );
    subplot(1, 2, 2);
    compare_lines(
        sample_times(1601:end), coeff(means0(1601:end), 0), coeff(means1(1601:end), 0),
        "styles-1d/diagnostic_mean.json"
    );
    legend("off");
    title(
        "$\\overline{w}(t),\\quad \\eta=\\textcolor{#1A5E99}{0},\\,\\textcolor{#C24F1F}{1}$",
        "Interpreter", "latex"
    );
    exportgraphics(
        "figures/1D-mode_shift_and_mean.png",
        options(width_cm=24, height_cm=9, dpi=180, layout="compact", overwrite=1)
    );

    % The solver stores 128 distinct periodic points. Index 1 is appended for
    % display at s=L and is never counted twice in statistics or the PDE update.
    matrix wrapped_columns = [1:128, 1];
    matrix figure_space = [spatial_nodes, L];

    % With output every 0.05 units, every tenth saved field corresponds to 0.5
    % time units. Both endpoints use identical image sampling at every grid point.
    matrix map_times = sample_times(1:10:end);
    pentarnionmatrix map_samples0 = samples0(1:10:end, wrapped_columns);
    pentarnionmatrix map_samples1 = samples1(1:10:end, wrapped_columns);

    % Grid spacing is 20/128. These one-based columns are s=0,5,10,15.
    % Entries from row 1601 onwards retain every saved time from 80 through 120.
    matrix probe_columns = [1, 33, 65, 97];
    matrix probe_times_late = sample_times(1601:end);
    pentarnionmatrix late_probes0 = samples0(1601:end, probe_columns);
    pentarnionmatrix late_probes1 = samples1(1601:end, probe_columns);

    % Saved output rows 1, 1201 and 2401 are the fields at t=0,60,120.
    matrix snapshot_rows = [1, 1201, 2401];
    pentarnionmatrix snapshots0 = samples0(snapshot_rows, wrapped_columns);
    pentarnionmatrix snapshots1 = samples1(snapshot_rows, wrapped_columns);

    record plate_export = options(
        width_cm=28,
        height_cm=14.5,
        dpi=180,
        layout="compact",
        overwrite=1
    );

    % Zero-based component numbers are w, x, y, z, u in p=w+xi+yj+zk+u*ell.
    % Each coordinate has two map styles and one shared style for each line panel.
    for (component_index=0:4) {
        record plate_styles = options(
            field0 = "styles-1d/scalar_eta0.json",
            field1 = "styles-1d/scalar_eta1.json",
            probes = "styles-1d/scalar_probes_eta0.json",
            profiles = "styles-1d/scalar_profiles_eta0.json"
        );
        string plate_path = "figures/1D-component_scalar.png";

        if (component_index == 0) {
            figure(21, "Name", "w(s,t)", "NumberTitle", "off");
        }
        if (component_index == 1) {
            figure(22, "Name", "x(s,t)", "NumberTitle", "off");
            plate_styles = options(
                field0 = "styles-1d/i_eta0.json",
                field1 = "styles-1d/i_eta1.json",
                probes = "styles-1d/i_probes_eta0.json",
                profiles = "styles-1d/i_profiles_eta0.json"
            );
            plate_path = "figures/1D-component_i.png";
        }
        if (component_index == 2) {
            figure(23, "Name", "y(s,t)", "NumberTitle", "off");
            plate_styles = options(
                field0 = "styles-1d/j_eta0.json",
                field1 = "styles-1d/j_eta1.json",
                probes = "styles-1d/j_probes_eta0.json",
                profiles = "styles-1d/j_profiles_eta0.json"
            );
            plate_path = "figures/1D-component_j.png";
        }
        if (component_index == 3) {
            figure(24, "Name", "z(s,t)", "NumberTitle", "off");
            plate_styles = options(
                field0 = "styles-1d/k_eta0.json",
                field1 = "styles-1d/k_eta1.json",
                probes = "styles-1d/k_probes_eta0.json",
                profiles = "styles-1d/k_profiles_eta0.json"
            );
            plate_path = "figures/1D-component_k.png";
        }
        if (component_index == 4) {
            figure(25, "Name", "u(s,t)", "NumberTitle", "off");
            plate_styles = options(
                field0 = "styles-1d/ell_eta0.json",
                field1 = "styles-1d/ell_eta1.json",
                probes = "styles-1d/ell_probes_eta0.json",
                profiles = "styles-1d/ell_profiles_eta0.json"
            );
            plate_path = "figures/1D-component_ell.png";
        }

        % Panel 1 begins the eta=0 row; panel 4 begins the eta=1 row.
        draw_component_row(
            1,
            figure_space,
            map_times,
            coeff(map_samples0, component_index),
            probe_times_late,
            coeff(late_probes0, component_index),
            coeff(snapshots0, component_index),
            component_index,
            plate_styles.field0,
            plate_styles.probes,
            plate_styles.profiles
        );
        draw_component_row(
            4,
            figure_space,
            map_times,
            coeff(map_samples1, component_index),
            probe_times_late,
            coeff(late_probes1, component_index),
            coeff(snapshots1, component_index),
            component_index,
            plate_styles.field1,
            plate_styles.probes,
            plate_styles.profiles
        );
        exportgraphics(plate_path, plate_export);
    }

    % A paired 3D view shows the scalar coefficient as surface height. Every
    % second point of the display grid is enough to show its geometry
    % (time spacing 1, space spacing 0.3125, both periodic endpoints included).
    matrix surface_space = figure_space(1:2:end);
    matrix surface_times = map_times(1:2:end);
    figure(26, "Name", "w(s,t) – surfaces", "NumberTitle", "off");
    subplot(1, 2, 1);
    surf(surface_space, surface_times, coeff(map_samples0(1:2:end, 1:2:end), 0));
    loadplottemplate("styles-1d/surface_eta0.json");
    subplot(1, 2, 2);
    surf(surface_space, surface_times, coeff(map_samples1(1:2:end, 1:2:end), 0));
    loadplottemplate("styles-1d/surface_eta1.json");
    exportgraphics(
        "figures/1D-scalar_surfaces.png",
        options(width_cm=23, height_cm=11, dpi=180, layout="compact", overwrite=1)
    );

    % Mesh view of the scalar coefficient. The coarser display grid leaves the
    % wire edges visible when the entire 120-unit time interval fits on one page.
    % Both panels share the same height and colour limits as the filled surfaces.
    matrix mesh_positions = figure_space(1:8:end);
    matrix mesh_times = map_times(1:2:end);
    matrix mesh_scalar0 = coeff(map_samples0(1:2:end, 1:8:end), 0);
    matrix mesh_scalar1 = coeff(map_samples1(1:2:end, 1:8:end), 0);

    figure(27, "Name", "w(s,t) – meshes", "NumberTitle", "off");
    subplot(1, 2, 1);
    mesh(mesh_positions, mesh_times, mesh_scalar0);
    loadplottemplate("styles-1d/surface_eta0.json");
    subplot(1, 2, 2);
    mesh(mesh_positions, mesh_times, mesh_scalar1);
    loadplottemplate("styles-1d/surface_eta1.json");
    exportgraphics(
        "figures/1D-scalar_wireframes.png",
        options(width_cm=23, height_cm=11, dpi=180, layout="compact", overwrite=1)
    );

    % The diagnostic interval is 0.5 time units; the stored PDE interval remains 0.05.
    pentarnionmatrix stat_samples0 = samples0(1:10:end, :);
    pentarnionmatrix stat_samples1 = samples1(1:10:end, :);
    pentarnionmatrix stat_means0 = means0(1:10:end);
    pentarnionmatrix stat_means1 = means1(1:10:end);

    % The mean curves display the last forty time units at full output resolution.
    matrix stat_late_times = sample_times(1601:end);
    pentarnionmatrix stat_late_means0 = means0(1601:end);
    pentarnionmatrix stat_late_means1 = means1(1601:end);

    figure(28, "Name", "w, x, y, z, u – spatial means and RMS", "NumberTitle", "off");

    subplot(2, 2, 1);
    loadplottemplate("styles-1d/stat_rms_eta0.json");
    plot_time_series(diagnostic_times, coefficient_log_rms(stat_samples0, stat_means0));

    subplot(2, 2, 2);
    loadplottemplate("styles-1d/stat_mean_eta0.json");
    plot_time_series(stat_late_times, mean_coefficient_traces(stat_late_means0));

    subplot(2, 2, 3);
    loadplottemplate("styles-1d/stat_rms_eta1.json");
    plot_time_series(diagnostic_times, coefficient_log_rms(stat_samples1, stat_means1));

    subplot(2, 2, 4);
    loadplottemplate("styles-1d/stat_mean_eta1.json");
    plot_time_series(stat_late_times, mean_coefficient_traces(stat_late_means1));

    exportgraphics(
        "figures/1D-coefficient_statistics.png",
        options(width_cm=24, height_cm=14, dpi=180, layout="compact", overwrite=1)
    );
}

% Interpolate one real coefficient on the uniform periodic grid. Each row
% is a saved time, and the input columns omit the repeated endpoint.
function matrix periodic_cubic_profiles(matrix values, integer subdivisions) {
    integer nodes = size(values, 2);
    matrix next_values = values(:, [2:nodes, 1]);
    matrix right_change = next_values - values;
    matrix left_change = right_change(:, [nodes, 1:(nodes - 1)]);

    % Use the smaller slope magnitude when both slopes have the same sign.
    % At an extremum or plateau the shared nodal tangent is zero.
    matrix left_magnitude = abs(left_change);
    matrix right_magnitude = abs(right_change);
    matrix smaller_magnitude = (left_magnitude + right_magnitude
        - abs(left_magnitude - right_magnitude))/2;
    matrix tangents = ((sign(left_change) + sign(right_change))/2).*smaller_magnitude;
    matrix next_tangents = tangents(:, [2:nodes, 1]);

    integer intervals = subdivisions*nodes;
    matrix refined = zeros(size(values, 1), intervals + 1);
    refined(:, 1:subdivisions:intervals) = values;
    refined(:, intervals + 1) = values(:, 1);
    for (offset = 1:(subdivisions - 1)) {
        real fraction = offset/subdivisions;
        real square = fraction*fraction;
        real cube = square*fraction;
        refined(:, (1 + offset):subdivisions:intervals) =
            (2*cube - 3*square + 1)*values + (-2*cube + 3*square)*next_values
            + (cube - 2*square + fraction)*tangents + (cube - square)*next_tangents;
    }
    return refined;
}

% Take a saved profile every 0.6 s of model time. Interpolation refines only
% the spatial display grid and wraps both the values and slopes at the seam.
function record make_profile_frames(
    pentarnionmatrix samples,
    realmatrix sample_times,
    realmatrix positions,
    real period_length
) {
    matrix frame_rows = 1:12:2401;
    pentarnionmatrix nodal_values = samples(frame_rows, :);
    integer subdivisions = 4;
    pentarnionmatrix refined_values =
        periodic_cubic_profiles(coeff(nodal_values, 0), subdivisions)
        + periodic_cubic_profiles(coeff(nodal_values, 1), subdivisions)*i
        + periodic_cubic_profiles(coeff(nodal_values, 2), subdivisions)*j
        + periodic_cubic_profiles(coeff(nodal_values, 3), subdivisions)*k
        + periodic_cubic_profiles(coeff(nodal_values, 4), subdivisions)*ell;
    return options(
        dimension = 1,
        x = linspace(positions(1), period_length, size(refined_values, 2)),
        t = sample_times(frame_rows),
        values = refined_values,
        algebra_id = "A_gamma_v1",
        gamma = 1,
        basis_labels = "1,i,j,k,ell"
    );
}

function void write_profile_movie(
    record frames,
    integer component_index,
    string component_label,
    string mp4_path
) {
    % The vertical scale is fixed over the full clip. The frame title shows t.
    record movie_settings = options(
        component = component_index,
        fps = 15,
        max_frames = 201,
        width = 640,
        height = 360,
        font_family = "serif",
        font_size = 12,
        title = component_label,
        xlabel = "Space, s",
        ylabel = component_label,
        max_bytes = 90000000,
        max_seconds = 300,
        overwrite = 1
    );
    record saved = exportvideo(frames, mp4_path, movie_settings);
    assert(saved.frames == 201);
    assert(saved.source_duration_seconds == 120);
    display("Exported spatial-profile movie", saved.path);
}

% Encode the five coefficients of each endpoint as separate MP4s.
function void write_endpoint_movies(
    pentarnionmatrix samples,
    realmatrix sample_times,
    realmatrix positions,
    real period_length,
    integer endpoint
) {
    record frames = make_profile_frames(samples, sample_times, positions, period_length);
    if (endpoint == 0) {
        write_profile_movie(frames, 0, "Scalar component", "movies/1D-eta0-scalar.mp4");
        write_profile_movie(frames, 1, "$i$ component", "movies/1D-eta0-i.mp4");
        write_profile_movie(frames, 2, "$j$ component", "movies/1D-eta0-j.mp4");
        write_profile_movie(frames, 3, "$k$ component", "movies/1D-eta0-k.mp4");
        write_profile_movie(frames, 4, "$\\ell$ component", "movies/1D-eta0-ell.mp4");
    } else {
        write_profile_movie(frames, 0, "Scalar component", "movies/1D-eta1-scalar.mp4");
        write_profile_movie(frames, 1, "$i$ component", "movies/1D-eta1-i.mp4");
        write_profile_movie(frames, 2, "$j$ component", "movies/1D-eta1-j.mp4");
        write_profile_movie(frames, 3, "$k$ component", "movies/1D-eta1-k.mp4");
        write_profile_movie(frames, 4, "$\\ell$ component", "movies/1D-eta1-ell.mp4");
    }
}

pentarnion A = -1/2 - 2*i + j/2 - k - ell/2;
pentarnion B = 1 + 2*j - ell/2;
pentarnion base_state = (1 - i - j + k - ell)/2;

% The mesh omits the repeated right endpoint. The three small harmonics
% perturb the scalar, j, and ell coefficients of the same uniform state.
% The sample selectors in the figure and movie routines below are for this
% published grid and output schedule.
real L = 20;
integer node_count = 128;
real pi = 3.141592653589793;
matrix spatial_nodes = (0:(node_count - 1))*(L/node_count);
matrix phase = (2*pi/L)*spatial_nodes;
matrix scalar_seed = 0.001*sin(phase);
matrix j_seed = 0.0007*cos(2*phase);
matrix ell_seed = 0.0004*sin(3*phase + 0.3);
pentarnionmatrix initial_field = base_state + scalar_seed + j_seed*j + ell_seed*ell;

% Both bracketings start on the same grid with the same perturbations.
record field_eta0 = solve_endpoint(spatial_nodes, initial_field, L, A, B, 0);
record field_eta1 = solve_endpoint(spatial_nodes, initial_field, L, A, B, 1);

export_figures(
    field_eta0.t,
    field_eta0.values,
    field_eta1.values,
    field_eta0.mean,
    field_eta1.mean,
    field_eta0.spatial_rms,
    field_eta1.spatial_rms,
    spatial_nodes,
    phase,
    pi,
    L,
    B
);

if (write_mp4) {
    record video_capabilities = uicapabilities();
    if (video_capabilities.mp4) {
        write_endpoint_movies(field_eta0.values, field_eta0.t, field_eta0.x, L, 0);
        write_endpoint_movies(field_eta1.values, field_eta1.t, field_eta1.x, L, 1);
    } else {
        display("MP4 export requires a Windows H.264 encoder.");
    }
}

display("The 1D Pentarnion PDE project has finished.");
