% Pentarnion reaction-diffusion in two spatial dimensions.
%
% Model:
%   p_t = nu*(p_s1s1 + p_s2s2) + A*p
%         + (1 - eta)*B*(p*p) + eta*(B*p)*p.
%
% The field is p(s1,s2,t) = w + x*i + y*j + z*k + u*ell.
% The spatial coordinates are s1 and s2; x and y remain field components.
% eta = 0 uses B(pp), and eta = 1 uses (Bp)p. Both runs use gamma = 1.
%
% Open the accompanying project.pprj, then use Run File on this script.
% Figures are written to figures/ and movies to movies/, with a 2D- prefix.
% Each component also has a one-row paper figure containing eta=0 only:
%   figures/2D-w-snapshots-paper.png
%   figures/2D-x-snapshots-paper.png
%   figures/2D-y-snapshots-paper.png
%   figures/2D-z-snapshots-paper.png
%   figures/2D-u-snapshots-paper.png
% The same five paper rows are also available as full-grid surfaces in
% figures/3D-{w,x,y,z,u}-snapshots-paper.png.
% The original two-row comparison figures are exported as before.
% Static plots hide Studio's automatic coordinate/algebra footer and retain
% their mathematical captions.
% The accompanying style files only set appearance and common colour limits.
% All computations, validation, diagnostics and exports are in this file.
%
% A movie frame is an instantaneous field over the s1-s2 plane.
% Time advances between frames; it is not a spatial surface coordinate.

use_algebra("A_gamma", gamma=1);
clear;
clc;
close("all");

% This allowance covers the script's array operations and figure construction.
% Every native PDE call retains its separate, existing work and memory bounds.
parlimits(options(operations=100000000));

% Keep the parentheses explicit: changing them is the scientific experiment.
% Time and both spatial coordinates are required by the native PDE2 callback.
native function pentarnion reaction_2d(
    pentarnion p,
    real time,
    real s1,
    real s2,
    pentarnion A,
    pentarnion B,
    real eta
) {
    % Evaluate only the selected bracketing in the two endpoint experiments.
    if (eta == 0) {
        return A*p + B*(p*p);
    }
    if (eta == 1) {
        return A*p + (B*p)*p;
    }
    return A*p + (1 - eta)*(B*(p*p)) + eta*((B*p)*p);
}

% The one-dimensional callback is used only in the dimensional-reduction check.
native function pentarnion reaction_1d(
    pentarnion p,
    real time,
    real s1,
    pentarnion A,
    pentarnion B,
    real eta
) {
    if (eta == 0) {
        return A*p + B*(p*p);
    }
    if (eta == 1) {
        return A*p + (B*p)*p;
    }
    return A*p + (1 - eta)*(B*(p*p)) + eta*((B*p)*p);
}

% A zero reaction isolates the two-dimensional diffusion operator.
native function pentarnion diffusion_only(
    pentarnion p,
    real time,
    real s1,
    real s2
) {
    return 0*p;
}

function real maximum_entry(matrix values) {
    % Reduce by columns, then reduce that row. Flattening a full history
    % would create a vector longer than Studio's per-dimension allowance.
    matrix column_peaks = max(values);
    matrix peak = max(column_peaks);
    return peak(1);
}

function real maximum_field_error(
    pentarnionmatrix first_field,
    pentarnionmatrix second_field
) {
    pentarnionmatrix difference = first_field - second_field;
    return sqrt(maximum_entry(norm2(difference)));
}

function record settings_2d(
    real L1,
    real L2,
    real nu,
    real start_time,
    real end_time,
    real time_step,
    real sample_step,
    pentarnion A,
    pentarnion B,
    real eta
) {
    return options(
        boundary = "periodic",
        integrator = "rk4",
        length_x = L1,
        length_y = L2,
        diffusion = nu,
        t0 = start_time,
        t1 = end_time,
        time_step = time_step,
        sample_step = sample_step,
        parameters = options(A=A, B=B, eta=eta),
        threads = 8,
        max_steps = 1200,
        max_reaction_evaluations = 20000000,
        max_wall_seconds = 300
    );
}

% Validate a non-square grid so that exchanging the two spatial axes cannot
% accidentally pass. The Fourier mode varies in both directions and carries
% all five algebra coordinates. Compare with the exact centred-difference
% decay rate; comparison with the continuum rate would also include space error.
function void check_two_dimensional_diffusion(real pi) {
    integer N1 = 16;
    integer N2 = 12;
    real L1 = 20;
    real L2 = 16;
    real nu = 0.1;
    real final_time = 1;
    real time_step = 0.005;
    real h1 = L1/N1;
    real h2 = L2/N2;

    matrix s1 = (0:(N1 - 1))*h1;
    matrix s2 = (0:(N2 - 1))*h2;
    matrix theta1 = ones(N2, 1)*((2*pi/L1)*s1);
    matrix theta2 = transpose((2*pi/L2)*s2)*ones(1, N1);
    matrix mode = sin(theta1).*cos(2*theta2);
    pentarnion direction = 1 + i - j/2 + k/3 + ell/5;
    pentarnionmatrix initial_field = mode*direction;

    record settings = options(
        boundary = "periodic",
        integrator = "rk4",
        length_x = L1,
        length_y = L2,
        diffusion = nu,
        t0 = 0,
        t1 = final_time,
        time_step = time_step,
        sample_step = 0.5,
        max_steps = 250,
        max_reaction_evaluations = 1000000,
        max_wall_seconds = 60
    );
    record diffusion_field = pdesolve2(diffusion_only, s1, s2, initial_field, settings);
    real decay_rate = -4*nu*(sin(pi/N1)^2/h1^2 + sin(2*pi/N2)^2/h2^2);
    pentarnionmatrix expected = exp(decay_rate*final_time)*initial_field;
    pentarnionmatrix computed = pdeslice(diffusion_field, length(diffusion_field.t));
    real maximum_difference = maximum_field_error(computed, expected);

    display("2D diffusion check: maximum five-coordinate error", maximum_difference);
    assert(maximum_difference < 1e-9);
}

% Initial data independent of s2 must follow the one-dimensional PDE exactly
% at matching spatial and temporal resolution. This also checks field ordering
% and the Pentarnion callback for each of the two bracketings.
function void check_one_dimensional_reduction(
    real pi,
    pentarnion A,
    pentarnion B,
    pentarnion base_state
) {
    integer N1 = 16;
    integer N2 = 8;
    real L1 = 20;
    real L2 = 16;
    matrix s1 = (0:(N1 - 1))*(L1/N1);
    matrix s2 = (0:(N2 - 1))*(L2/N2);
    matrix theta = (2*pi/L1)*s1;
    pentarnionmatrix initial_1d = base_state + 0.001*sin(theta) + 0.0007*cos(2*theta)*j;
    pentarnionmatrix initial_2d = ones(N2, 1)*initial_1d;

    for (endpoint = 0:1) {
        record first_settings = options(
            method = "fd",
            boundary = "periodic",
            integrator = "rk4",
            length = L1,
            diffusion = 0.1,
            t0 = 0,
            t1 = 0.25,
            time_step = 0.005,
            sample_step = 0.25,
            parameters = options(A=A, B=B, eta=endpoint),
            max_steps = 60,
            max_reaction_evaluations = 100000,
            max_wall_seconds = 60
        );
        record second_settings = settings_2d(
            L1, L2, 0.1, 0, 0.25, 0.005, 0.25, A, B, endpoint
        );
        record first_solution = pdesolve(reaction_1d, s1, initial_1d, first_settings);
        record second_solution = pdesolve2(reaction_2d, s1, s2, initial_2d, second_settings);
        pentarnionmatrix expected = ones(N2, 1)*first_solution.values(end, :);
        pentarnionmatrix computed = pdeslice(second_solution, length(second_solution.t));
        real maximum_difference = maximum_field_error(computed, expected);

        display("1D reduction check: eta and maximum five-coordinate error", endpoint, maximum_difference);
        assert(maximum_difference < 1e-10);
    }
}

% Integrate consecutive, non-overlapping time intervals. Each call starts from
% the preceding call's full final state; this is one continuous trajectory.
% The short calls keep native callback work within Studio's existing limit.
% Duplicate samples at interval boundaries are excluded from the assembled data.
function record solve_endpoint_2d(
    matrix s1,
    matrix s2,
    pentarnionmatrix initial_field,
    real L1,
    real L2,
    real nu,
    real final_time,
    real time_step,
    real sample_step,
    real chunk_duration,
    pentarnion A,
    pentarnion B,
    integer endpoint
) {
    integer N1 = length(s1);
    integer N2 = length(s2);
    integer spatial_count = N1*N2;
    matrix scheduled_times = transpose(0:sample_step:final_time);
    matrix chunk_starts = 0:chunk_duration:(final_time - chunk_duration);
    integer sample_count = length(scheduled_times);

    % Both endpoints must fit together in the retained workspace. Reserving
    % at most five million coordinates for their complete saved fields leaves
    % room for one seam-closed movie record and the small diagnostic arrays.
    % A 64-by-64 grid with 121 saved times satisfies these bounds.
    assert(sample_count*spatial_count <= 1000000);
    assert(2*sample_count*spatial_count*5 <= 5000000);
    assert(abs(chunk_starts(end) + chunk_duration - final_time) < 1e-10);

    matrix saved_times = zeros(sample_count, 1);
    pentarnionmatrix saved_values = zeros(sample_count, spatial_count);
    pentarnionmatrix saved_means = zeros(sample_count, 1);
    matrix saved_spread = zeros(sample_count, 1);
    pentarnionmatrix current_field = initial_field;
    integer next_row = 1;

    displayprogress("Starting 2D endpoint eta", endpoint);

    for (chunk_index = 1:length(chunk_starts)) {
        real start_time = chunk_starts(chunk_index);
        real end_time = start_time + chunk_duration;
        record settings = settings_2d(
            L1, L2, nu, start_time, end_time,
            time_step, sample_step, A, B, endpoint
        );
        record chunk = pdesolve2(reaction_2d, s1, s2, current_field, settings);

        integer first_source_row = 2;
        if (chunk_index == 1) {
            first_source_row = 1;
        }
        integer rows_to_copy = length(chunk.t) - first_source_row + 1;
        integer last_destination_row = next_row + rows_to_copy - 1;
        saved_times(next_row:last_destination_row) = chunk.t(first_source_row:end);
        saved_values(next_row:last_destination_row, :) = chunk.values(first_source_row:end, :);
        saved_means(next_row:last_destination_row) = chunk.mean(first_source_row:end);
        saved_spread(next_row:last_destination_row) = chunk.spatial_rms(first_source_row:end);

        % pdeslice preserves node ordering and all five coordinates. A direct
        % reshape of the flattened values would use a different array order.
        current_field = pdeslice(chunk, length(chunk.t));
        next_row = last_destination_row + 1;
        displayprogress("Completed eta, model time t(s)", endpoint, end_time);
    }

    assert(next_row == sample_count + 1);
    assert(maximum_entry(abs(saved_times - scheduled_times)) < 1e-9);
    real initial_rms = sqrt((0.001^2 + 0.0007^2 + 0.0004^2)/2);
    assert(abs(saved_spread(1) - initial_rms) < 1e-12);

    return options(
        dimension = 2,
        nx = N1,
        ny = N2,
        x = s1,
        y = s2,
        t = saved_times,
        values = saved_values,
        mean = saved_means,
        spatial_rms = saved_spread,
        algebra_id = "A_gamma_v1",
        gamma = 1,
        basis_labels = "1,i,j,k,ell"
    );
}

% Use each distinct periodic node once in statistics. The norm is the
% Euclidean norm of all five coefficients, not a presumed conserved energy.
function matrix associator_rms_2d(
    pentarnionmatrix samples,
    pentarnion B
) {
    % Work with one saved spatial field at a time. This retains all grid
    % nodes in the statistic without allocating several full histories.
    integer sample_count = size(samples, 1);
    matrix rms = zeros(sample_count, 1);
    for (sample_index = 1:sample_count) {
        pentarnionmatrix p = samples(sample_index, :);
        pentarnionmatrix grouped_last = (B*p).*p;
        pentarnionmatrix grouped_first = B*(p.*p);
        pentarnionmatrix defect = grouped_last - grouped_first;
        matrix mean_square = mean(norm2(defect), 2);
        rms(sample_index) = sqrt(mean_square(1));
    }
    return rms;
}


% Plot helpers for the two-dimensional Pentarnion experiment.
% The five component templates carry the physical labels w, x, y, z and u.
% They also set one fixed height/colour range for each component.
% Reusing those templates keeps every time and both bracketings comparable.

function record make_snapshot_field_2d(
    matrix s1_nodes,
    matrix s2_nodes,
    matrix model_times,
    pentarnionmatrix samples
) {
    % Keep just the three physical times used by the paper panels.
    % pdeslice reads its input history, so a compact presentation record
    % avoids scanning all 121 times again for each of the 32 plotted panels.
    matrix selected_rows = [41, 81, 121];
    matrix selected_times = model_times(selected_rows);
    pentarnionmatrix selected_values = samples(selected_rows, :);
    return options(
        dimension = 2,
        nx = length(s1_nodes),
        ny = length(s2_nodes),
        x = s1_nodes,
        y = s2_nodes,
        t = selected_times,
        values = selected_values,
        algebra_id = "A_gamma_v1",
        gamma = 1,
        basis_labels = "1,i,j,k,ell"
    );
}

function void plot2d_snapshot_caption(
    integer endpoint,
    integer physical_time
) {
    % Literal text is required by the current title/caption language API.
    if (endpoint == 0) {
        if (physical_time == 40) {
            caption("$\\eta=0,\\ B(pp),\\ t=40\\,\\mathrm{s},\\ \\gamma=1$", "Interpreter", "latex");
        }
        if (physical_time == 80) {
            caption("$\\eta=0,\\ B(pp),\\ t=80\\,\\mathrm{s},\\ \\gamma=1$", "Interpreter", "latex");
        }
        if (physical_time == 120) {
            caption("$\\eta=0,\\ B(pp),\\ t=120\\,\\mathrm{s},\\ \\gamma=1$", "Interpreter", "latex");
        }
    } else {
        if (physical_time == 40) {
            caption("$\\eta=1,\\ (Bp)p,\\ t=40\\,\\mathrm{s},\\ \\gamma=1$", "Interpreter", "latex");
        }
        if (physical_time == 80) {
            caption("$\\eta=1,\\ (Bp)p,\\ t=80\\,\\mathrm{s},\\ \\gamma=1$", "Interpreter", "latex");
        }
        if (physical_time == 120) {
            caption("$\\eta=1,\\ (Bp)p,\\ t=120\\,\\mathrm{s},\\ \\gamma=1$", "Interpreter", "latex");
        }
    }
}

function void plot2d_snapshot_panel(
    record field,
    matrix s1_nodes,
    matrix s2_nodes,
    integer saved_row,
    integer physical_time,
    integer component_index,
    integer endpoint,
    string template_path
) {
    % pdeslice returns rows along s2 and columns along s1.
    % Close the periodic seam for display only. It is never included in
    % either the PDE update or the spatial means and RMS diagnostics.
    integer N1 = length(s1_nodes);
    integer N2 = length(s2_nodes);
    real L1 = s1_nodes(N1) + s1_nodes(2) - s1_nodes(1);
    real L2 = s2_nodes(N2) + s2_nodes(2) - s2_nodes(1);
    matrix display_s1 = [s1_nodes, L1];
    matrix display_s2 = [s2_nodes, L2];
    matrix wrapped_columns = [1:N1, 1];
    matrix wrapped_rows = [1:N2, 1];
    matrix values = pdeslice(field, saved_row, component_index);

    imagesc(display_s1, display_s2, values(wrapped_rows, wrapped_columns));
    loadplottemplate(template_path);
    axis("equal");
    plot2d_snapshot_caption(endpoint, physical_time);
}

function void plot2d_snapshot_plate(
    record field_eta0,
    record field_eta1,
    matrix s1_nodes,
    matrix s2_nodes,
    integer component_index,
    integer figure_number,
    string template_path,
    string destination,
    string paper_destination
) {
    % The compact snapshot record has rows 1, 2, 3 at t=40,80,120 s.
    % First build one row containing eta=0 at the three physical times.
    % Export this row for the paper before adding the eta=1 comparison row.
    % Reusing the existing panels avoids copying fields or repeating plots.
    figure(figure_number, "Name", "2D Pentarnion: spatial snapshots", "NumberTitle", "off");
    clf;

    subplot(1, 3, 1);
    plot2d_snapshot_panel(field_eta0, s1_nodes, s2_nodes, 1, 40, component_index, 0, template_path);
    subplot(1, 3, 2);
    plot2d_snapshot_panel(field_eta0, s1_nodes, s2_nodes, 2, 80, component_index, 0, template_path);
    subplot(1, 3, 3);
    plot2d_snapshot_panel(field_eta0, s1_nodes, s2_nodes, 3, 120, component_index, 0, template_path);

    % Keep the component's fixed colour limits in every paper panel.
    % A 28 cm by 9 cm row preserves the size of each comparison panel.
    exportgraphics(
        paper_destination,
        options(width_cm=28, height_cm=9, dpi=300, overwrite=1)
    );

    % Expanding the layout preserves the first three panels and their styles.
    % Add eta=1 only after the paper figure has been written to its own file.
    subplot(2, 3, 4);
    plot2d_snapshot_panel(field_eta1, s1_nodes, s2_nodes, 1, 40, component_index, 1, template_path);
    subplot(2, 3, 5);
    plot2d_snapshot_panel(field_eta1, s1_nodes, s2_nodes, 2, 80, component_index, 1, template_path);
    subplot(2, 3, 6);
    plot2d_snapshot_panel(field_eta1, s1_nodes, s2_nodes, 3, 120, component_index, 1, template_path);

    exportgraphics(
        destination,
        options(width_cm=28, height_cm=18, dpi=180, overwrite=1)
    );
}

function void plot2d_surface_plate(
    record field_eta0,
    matrix s1_nodes,
    matrix s2_nodes,
    integer component_index,
    integer figure_number,
    string component_name
) {
    % Keep every simulated node and repeat only the first strip at the
    % periodic seam, as in the 2D snapshots. The second spatial dimension
    % stays on the horizontal plane; the field component supplies height.
    integer N1 = length(s1_nodes);
    integer N2 = length(s2_nodes);
    real L1 = s1_nodes(N1) + s1_nodes(2) - s1_nodes(1);
    real L2 = s2_nodes(N2) + s2_nodes(2) - s2_nodes(1);
    matrix display_s1 = [s1_nodes, L1];
    matrix display_s2 = [s2_nodes, L2];
    matrix wrapped_columns = [1:N1, 1];
    matrix wrapped_rows = [1:N2, 1];
    string template_path = text.concat("styles-2d/", component_name, ".json");
    string destination = text.concat("figures/3D-", component_name, "-snapshots-paper.png");

    clf;
    for (saved_row = 1:3) {
        integer physical_time = 40*saved_row;
        subplot(1, 3, saved_row);
        matrix values = pdeslice(field_eta0, saved_row, component_index);
        surf(display_s1, display_s2, values(wrapped_rows, wrapped_columns));
        % Match the heat maps' colour scale and retain a common vertical
        % range and camera in all three panels of this component.
        loadplottemplate(template_path);
        grid("on");
        figcamera(figure_number, saved_row, options(azimuth=-40.0, elevation=29.0));
        if (component_index == 4) {
            zlabel("$u\\,(\\ell)$", "Interpreter", "latex");
        }
        plot2d_snapshot_caption(0, physical_time);
    }

    exportgraphics(
        destination,
        options(width_cm=28, height_cm=8.7, dpi=300, layout="compact", overwrite=1)
    );
}

function void plot2d_paper_surfaces(record snapshots_eta0, matrix s1_nodes, matrix s2_nodes) {
    figure(31, "Name", "3D Pentarnion: w snapshots", "NumberTitle", "off");
    plot2d_surface_plate(snapshots_eta0, s1_nodes, s2_nodes, 0, 31, "w");
    figure(32, "Name", "3D Pentarnion: x snapshots", "NumberTitle", "off");
    plot2d_surface_plate(snapshots_eta0, s1_nodes, s2_nodes, 1, 32, "x");
    figure(33, "Name", "3D Pentarnion: y snapshots", "NumberTitle", "off");
    plot2d_surface_plate(snapshots_eta0, s1_nodes, s2_nodes, 2, 33, "y");
    figure(34, "Name", "3D Pentarnion: z snapshots", "NumberTitle", "off");
    plot2d_surface_plate(snapshots_eta0, s1_nodes, s2_nodes, 3, 34, "z");
    figure(35, "Name", "3D Pentarnion: u snapshots", "NumberTitle", "off");
    plot2d_surface_plate(snapshots_eta0, s1_nodes, s2_nodes, 4, 35, "u");
}

function void plot2d_mesh_panel(
    record field,
    matrix s1_nodes,
    matrix s2_nodes,
    integer component_index,
    integer endpoint,
    string template_path
) {
    % A coarser rendering grid leaves the mesh edges visible. This does not
    % change the solution or the full-resolution snapshot figures.
    integer N1 = length(s1_nodes);
    integer N2 = length(s2_nodes);
    real L1 = s1_nodes(N1) + s1_nodes(2) - s1_nodes(1);
    real L2 = s2_nodes(N2) + s2_nodes(2) - s2_nodes(1);
    matrix display_s1 = [s1_nodes(1:2:N1), L1];
    matrix display_s2 = [s2_nodes(1:2:N2), L2];
    matrix wrapped_columns = [1:2:N1, 1];
    matrix wrapped_rows = [1:2:N2, 1];
    matrix values = pdeslice(field, 3, component_index);

    mesh(display_s1, display_s2, values(wrapped_rows, wrapped_columns));
    loadplottemplate(template_path);
    plot2d_snapshot_caption(endpoint, 120);
}

function void plot2d_mesh_pair(
    record field_eta0,
    record field_eta1,
    matrix s1_nodes,
    matrix s2_nodes
) {
    figure(26, "Name", "w(s₁,s₂,t): spatial mesh", "NumberTitle", "off");
    clf;
    subplot(1, 2, 1);
    plot2d_mesh_panel(field_eta0, s1_nodes, s2_nodes, 0, 0, "styles-2d/w.json");
    subplot(1, 2, 2);
    plot2d_mesh_panel(field_eta1, s1_nodes, s2_nodes, 0, 1, "styles-2d/w.json");
    exportgraphics(
        "figures/2D-w-mesh.png",
        options(width_cm=24, height_cm=11, dpi=180, overwrite=1)
    );
}

function record make_movie_field_2d(
    matrix s1_nodes,
    matrix s2_nodes,
    matrix model_times,
    pentarnionmatrix samples
) {
    % The saved times are already t=0,1,...,120 s. Closing the periodic
    % seam needs 121*(65*65) cells on the default grid. Create only one
    % endpoint's movie record at a time to respect the aggregate allowance.
    integer N1 = length(s1_nodes);
    integer N2 = length(s2_nodes);
    real L1 = s1_nodes(N1) + s1_nodes(2) - s1_nodes(1);
    real L2 = s2_nodes(N2) + s2_nodes(2) - s2_nodes(1);
    matrix movie_s1 = [s1_nodes, L1];
    matrix movie_s2 = [s2_nodes, L2];
    matrix movie_times = model_times;
    integer frame_count = length(movie_times);
    integer displayed_nodes = (N1 + 1)*(N2 + 1);
    assert(frame_count == 121);
    assert(frame_count*displayed_nodes <= 1000000);
    pentarnionmatrix movie_values = zeros(frame_count, displayed_nodes);

    % Native PDE2 values use row-major node order: successive s1 nodes form
    % one strip at fixed s2. Copy each strip explicitly, then repeat its
    % first node at s1=L1. This avoids the different order used by reshape.
    for (row_s2 = 1:N2) {
        integer first_source = (row_s2 - 1)*N1 + 1;
        integer last_source = row_s2*N1;
        integer first_destination = (row_s2 - 1)*(N1 + 1) + 1;
        integer last_destination = row_s2*(N1 + 1);
        matrix source_columns = [first_source:last_source, first_source];
        movie_values(:, first_destination:last_destination) = samples(
            :,
            source_columns
        );
    }

    % Repeat the complete first strip at s2=L2, including the corner node.
    % These seam copies are used only for rendering, never in diagnostics.
    integer first_seam_column = N2*(N1 + 1) + 1;
    movie_values(:, first_seam_column:displayed_nodes) = movie_values(:, 1:(N1 + 1));

    return options(
        dimension = 2,
        nx = N1 + 1,
        ny = N2 + 1,
        x = movie_s1,
        y = movie_s2,
        t = movie_times,
        values = movie_values,
        algebra_id = "A_gamma_v1",
        gamma = 1,
        basis_labels = "1,i,j,k,ell"
    );
}

function void plot2d_export_component_movie(
    record field,
    integer component_index,
    string component_label,
    string movie_title,
    string destination
) {
    % Use the labelled exportvideo API already used by the supplied 1D file.
    % Each frame is one instantaneous spatial field: horizontal coordinates
    % are s1 and s2, and the vertical coordinate is w, x, y, z or u.
    % Time is represented by successive frames, not a second surface axis.
    % This function writes directly to file and does not start playback.
    record movie_settings = options(
        component = component_index,
        mode = "surface",
        fps = 12,
        first = 1,
        last = 121,
        stride = 1,
        max_frames = 121,
        width = 960,
        height = 640,
        font_family = "serif",
        font_size = 14,
        title = movie_title,
        xlabel = "s₁",
        ylabel = "s₂",
        zlabel = component_label,
        max_bytes = 400000000,
        max_seconds = 300,
        overwrite = 1
    );
    record saved = exportvideo(field, destination, movie_settings);
    assert(saved.frames == 121);
    display("Exported 2D spatial field movie", saved.path);
}

function void plot2d_export_endpoint_movies(
    matrix s1_nodes,
    matrix s2_nodes,
    matrix model_times,
    pentarnionmatrix samples,
    integer endpoint
) {
    % This local record is released when the function returns. Keeping both
    % endpoints' seam-closed movie records at once would exceed the retained
    % array allowance while the two original field histories are also live.
    record movie_field = make_movie_field_2d(s1_nodes, s2_nodes, model_times, samples);

    if (endpoint == 0) {
        plot2d_export_component_movie(movie_field, 0, "w", "w | η = 0 | γ = 1 | B(pp)", "movies/2D-eta0-w.mp4");
        plot2d_export_component_movie(movie_field, 1, "x", "x | η = 0 | γ = 1 | B(pp)", "movies/2D-eta0-x.mp4");
        plot2d_export_component_movie(movie_field, 2, "y", "y | η = 0 | γ = 1 | B(pp)", "movies/2D-eta0-y.mp4");
        plot2d_export_component_movie(movie_field, 3, "z", "z | η = 0 | γ = 1 | B(pp)", "movies/2D-eta0-z.mp4");
        plot2d_export_component_movie(movie_field, 4, "u", "u | η = 0 | γ = 1 | B(pp)", "movies/2D-eta0-u.mp4");
    } else {
        plot2d_export_component_movie(movie_field, 0, "w", "w | η = 1 | γ = 1 | (Bp)p", "movies/2D-eta1-w.mp4");
        plot2d_export_component_movie(movie_field, 1, "x", "x | η = 1 | γ = 1 | (Bp)p", "movies/2D-eta1-x.mp4");
        plot2d_export_component_movie(movie_field, 2, "y", "y | η = 1 | γ = 1 | (Bp)p", "movies/2D-eta1-y.mp4");
        plot2d_export_component_movie(movie_field, 3, "z", "z | η = 1 | γ = 1 | (Bp)p", "movies/2D-eta1-z.mp4");
        plot2d_export_component_movie(movie_field, 4, "u", "u | η = 1 | γ = 1 | (Bp)p", "movies/2D-eta1-u.mp4");
    }
}

% The same colours identify eta=0 and eta=1 in every diagnostic panel.
% There are only two curves per comparison; the coloured heading is the key.
function void compare_2d_diagnostics(
    matrix horizontal,
    matrix eta0_values,
    matrix eta1_values
) {
    plotstyle(options(
        hold = 0,
        font_family = "serif",
        font_size = 12,
        line_width = 1.6,
        legend_visible = 0,
        context_visible = 0,
        grid_visible = 0,
        colors = [0.102, 0.310, 0.580; 0.722, 0.271, 0.090]
    ));
    plot(horizontal, eta0_values);
    hold("on");
    plot(horizontal, eta1_values);
    hold("off");
    xlabel("t(s)");
    title(
        "$\\eta=\\textcolor{#1A4F94}{0},\\,\\textcolor{#B84517}{1}$",
        "Interpreter", "latex"
    );
}

% sigma_s1s2(t) extends the original sigma_s to both spatial coordinates.
% The associator RMS is sqrt(mean(||(B*p)*p - B*(p*p)||_2^2)) over the grid.
% The third panel uses the spatial mean of w. No quantity here is described
% as a conserved energy or a proof of chaos.
function void export_2d_diagnostics(
    matrix sample_times,
    pentarnionmatrix samples_eta0,
    pentarnionmatrix samples_eta1,
    pentarnionmatrix means_eta0,
    pentarnionmatrix means_eta1,
    matrix spread_eta0,
    matrix spread_eta1,
    pentarnion B
) {
    % The associator is sampled every 2 s to avoid unnecessary large temporary
    % arrays. The spatial statistics still include all distinct grid nodes.
    matrix diagnostic_times = sample_times(1:2:end);
    matrix defect_eta0 = associator_rms_2d(samples_eta0(1:2:end, :), B);
    matrix defect_eta1 = associator_rms_2d(samples_eta1(1:2:end, :), B);
    matrix mean_w_eta0 = coeff(means_eta0, 0);
    matrix mean_w_eta1 = coeff(means_eta1, 0);

    figure(11, "Name", "2D Pentarnion: bracketing and spatial coherence", "NumberTitle", "off");
    clf;

    subplot(1, 3, 1);
    compare_2d_diagnostics(
        sample_times,
        log10(max(spread_eta0, 1e-12)),
        log10(max(spread_eta1, 1e-12))
    );
    ylabel("$\\log_{10}\\sigma_{s_1,s_2}(t)$", "Interpreter", "latex");
    caption("$\\gamma=1$", "Interpreter", "latex");

    subplot(1, 3, 2);
    compare_2d_diagnostics(diagnostic_times, defect_eta0, defect_eta1);
    ylabel("$\\mathrm{RMS}_{s_1,s_2}([B,p,p])$", "Interpreter", "latex");
    caption("$\\gamma=1$", "Interpreter", "latex");

    subplot(1, 3, 3);
    compare_2d_diagnostics(
        sample_times(81:end),
        mean_w_eta0(81:end),
        mean_w_eta1(81:end)
    );
    ylabel("$\\overline{w}(t)$", "Interpreter", "latex");
    caption("$\\gamma=1$", "Interpreter", "latex");

    exportgraphics(
        "figures/2D-bracketing-diagnostics.png",
        options(width_cm=28, height_cm=9, dpi=180, overwrite=1)
    );

    % CSV columns: t, sigma_eta0, sigma_eta1, mean_w_eta0, mean_w_eta1.
    matrix diagnostics = [sample_times, spread_eta0, spread_eta1, mean_w_eta0, mean_w_eta1];
    writematrix(diagnostics, "figures/2D-diagnostics.csv");

    % CSV columns: t, associator_RMS_eta0, associator_RMS_eta1.
    matrix associator_statistics = [diagnostic_times, defect_eta0, defect_eta1];
    writematrix(associator_statistics, "figures/2D-associator.csv");
}

% The templates use fixed ranges across both bracketings and all displayed
% times. Check those ranges before rendering, so a changed experiment cannot
% silently clip a component. When changing the model, update the matching
% template colour/height limits and the bounds in this helper together.
function void check_2d_display_ranges(
    pentarnionmatrix samples_eta0,
    pentarnionmatrix samples_eta1
) {
    matrix lower_bounds = [-4, -2, -4, -1.5, -1.5];
    matrix upper_bounds = [1.5, 1.5, 1.5, 3, 3];

    for (component_index = 0:4) {
        matrix values_eta0 = coeff(samples_eta0, component_index);
        matrix values_eta1 = coeff(samples_eta1, component_index);
        real minimum_eta0 = -maximum_entry(-values_eta0);
        real minimum_eta1 = -maximum_entry(-values_eta1);
        real maximum_eta0 = maximum_entry(values_eta0);
        real maximum_eta1 = maximum_entry(values_eta1);

        display("Component 0..4 = w,x,y,z,u; eta0/eta1 minima and maxima", component_index);
        display(minimum_eta0, maximum_eta0, minimum_eta1, maximum_eta1);
        assert(minimum_eta0 >= lower_bounds(component_index + 1));
        assert(minimum_eta1 >= lower_bounds(component_index + 1));
        assert(maximum_eta0 <= upper_bounds(component_index + 1));
        assert(maximum_eta1 <= upper_bounds(component_index + 1));
    }
}


% -------------------------------------------------------------------------
% Experiment settings.
% -------------------------------------------------------------------------
% This is a practical demonstration grid. For quantitative paper claims,
% repeat with finer spatial and temporal resolution and compare diagnostics.
% Late sensitive trajectories need not agree point by point under refinement.
boolean run_validation = true;
% Labelled MP4 export uses the same newer API as the supplied 1D script.
% Older Studio releases may provide a codec but not this exporter interface.
boolean write_mp4 = true;

real pi = 3.141592653589793;
real L1 = 20;
real L2 = 20;
real nu = 0.1;
integer N1 = 64;
integer N2 = 64;
real final_time = 120;
real time_step = 0.005;
real sample_step = 1;
real chunk_duration = 4;

pentarnion A = -1/2 - 2*i + j/2 - k - ell/2;
pentarnion B = 1 + 2*j - ell/2;
pentarnion base_state = (1 - i - j + k - ell)/2;

% Both axes contain distinct periodic nodes; the right endpoints are omitted.
% Field matrices have N2 rows along s2 and N1 columns along s1.
matrix s1_nodes = (0:(N1 - 1))*(L1/N1);
matrix s2_nodes = (0:(N2 - 1))*(L2/N2);
matrix theta1 = ones(N2, 1)*((2*pi/L1)*s1_nodes);
matrix theta2 = transpose((2*pi/L2)*s2_nodes)*ones(1, N1);

% Preserve the amplitudes and perturbed algebra components from the 1D file.
% The j perturbation varies along s2, and the ell perturbation is a mixed
% mode. This gives genuine two-dimensional dependence, not an extruded line.
matrix scalar_seed = 0.001*sin(theta1);
matrix j_seed = 0.0007*cos(2*theta2);
matrix ell_seed = 0.0004*sin(3*theta1 + theta2 + 0.3);
pentarnionmatrix initial_field = base_state + scalar_seed + j_seed*j + ell_seed*ell;

% The paper panels and movies below use the explicitly documented output
% schedule t=0,1,...,120. Change their selectors if changing this schedule.
% The plot templates also use the fixed spatial domain [0,20] x [0,20].
assert(final_time == 120);
assert(sample_step == 1);
assert(L1 == 20);
assert(L2 == 20);

if (run_validation) {
    check_two_dimensional_diffusion(pi);
    check_one_dimensional_reduction(pi, A, B, base_state);
}

record field_eta0 = solve_endpoint_2d(
    s1_nodes, s2_nodes, initial_field,
    L1, L2, nu, final_time, time_step, sample_step, chunk_duration,
    A, B, 0
);
record field_eta1 = solve_endpoint_2d(
    s1_nodes, s2_nodes, initial_field,
    L1, L2, nu, final_time, time_step, sample_step, chunk_duration,
    A, B, 1
);

check_2d_display_ranges(field_eta0.values, field_eta1.values);

% Indices 101..121 are the saved times t=100,101,...,120.
display("Mean spatial RMS on 100 <= t <= 120, eta = 0", mean(field_eta0.spatial_rms(101:end)));
display("Mean spatial RMS on 100 <= t <= 120, eta = 1", mean(field_eta1.spatial_rms(101:end)));

export_2d_diagnostics(
    field_eta0.t,
    field_eta0.values,
    field_eta1.values,
    field_eta0.mean,
    field_eta1.mean,
    field_eta0.spatial_rms,
    field_eta1.spatial_rms,
    B
);

% These small records contain the original spatial fields at t=40,80,120.
% The full histories remain available for the diagnostics and all movies.
record snapshots_eta0 = make_snapshot_field_2d(
    s1_nodes, s2_nodes, field_eta0.t, field_eta0.values
);
record snapshots_eta1 = make_snapshot_field_2d(
    s1_nodes, s2_nodes, field_eta1.t, field_eta1.values
);

plot2d_snapshot_plate(
    snapshots_eta0, snapshots_eta1, s1_nodes, s2_nodes,
    0, 21, "styles-2d/w.json",
    "figures/2D-w-snapshots.png",
    "figures/2D-w-snapshots-paper.png"
);
plot2d_snapshot_plate(
    snapshots_eta0, snapshots_eta1, s1_nodes, s2_nodes,
    1, 22, "styles-2d/x.json",
    "figures/2D-x-snapshots.png",
    "figures/2D-x-snapshots-paper.png"
);
plot2d_snapshot_plate(
    snapshots_eta0, snapshots_eta1, s1_nodes, s2_nodes,
    2, 23, "styles-2d/y.json",
    "figures/2D-y-snapshots.png",
    "figures/2D-y-snapshots-paper.png"
);
plot2d_snapshot_plate(
    snapshots_eta0, snapshots_eta1, s1_nodes, s2_nodes,
    3, 24, "styles-2d/z.json",
    "figures/2D-z-snapshots.png",
    "figures/2D-z-snapshots-paper.png"
);
plot2d_snapshot_plate(
    snapshots_eta0, snapshots_eta1, s1_nodes, s2_nodes,
    4, 25, "styles-2d/u.json",
    "figures/2D-u-snapshots.png",
    "figures/2D-u-snapshots-paper.png"
);
plot2d_mesh_pair(snapshots_eta0, snapshots_eta1, s1_nodes, s2_nodes);
plot2d_paper_surfaces(snapshots_eta0, s1_nodes, s2_nodes);

if (write_mp4) {
    record video_capabilities = uicapabilities();
    if (video_capabilities.mp4) {
        % Each file covers all of t=0..120 with a fixed scale within that clip.
        % Titles/axes use the exact field component names, not 'coefficient'.
        % Complete one endpoint before creating the next movie record.
        plot2d_export_endpoint_movies(
            s1_nodes, s2_nodes, field_eta0.t, field_eta0.values, 0
        );
        plot2d_export_endpoint_movies(
            s1_nodes, s2_nodes, field_eta1.t, field_eta1.values, 1
        );
    } else {
        display("MP4 export is unavailable in this Studio build; figures and numerical diagnostics are complete.");
    }
}

display("The 2D Pentarnion PDE experiment has finished.");
