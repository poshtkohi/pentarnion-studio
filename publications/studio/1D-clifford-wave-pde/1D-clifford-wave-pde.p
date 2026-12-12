% Periodic 1D Maxwell–Kerr wave in Cl(3,0), Section 5.1.
% The spatial coordinate s is parallel to e3, E is along e1 and H is along e2.
% In x=s/L and tau=v0*t/L the two conserved fields are D=d e1 and H=h e2.
close("all");
clc;
clear;
parlimits(options(operations=100000000));

algebra C = builtin_algebra("clifford", options(p=3, q=0));
element<C> J = C.e12;
assert(C.e1*C.e2 == J && J*C.e1 == -C.e2 && J*C.e2 == C.e1);

% Recover E from D = E + rho*((E*E)*E) in Cl(3,0).
% In the invariant vector sector, E*E = norm2(E)*C.one. Newton iterates on
% the Clifford vector E, and its corrections stay parallel to D. On that
% direction the derivative is the scalar 1 + 3*rho*norm2(E).
native function [element<C> flux_D, element<C> flux_H] maxwell_flux(
    real tau, real x, real n, element<C> D, element<C> H, real rho, element<C> J
) {
    element<C> E = D;
    if (rho > 0.0) {
        real D_squared = norm2(D);
        real cubic_weight = rho*D_squared;
        if (cubic_weight > 1.0) {
            % The cubic-only inverse is a tighter upper bound for strong Kerr response.
            E = D/exp(log(cubic_weight)/3.0);
        }
        real tolerance_squared = 1.0e-26*D_squared;
        while (true) {
            real weighted_square = rho*norm2(E);
            element<C> residual = (1.0 + weighted_square)*E - D;
            if (norm2(residual) <= tolerance_squared) {
                break;
            }
            real radial_derivative = 1.0 + 3.0*weighted_square;
            E = E - residual/radial_derivative;
        }
    }
    return n*(J*H), n*(-(J*E));
}

% Physical constants and scaling. The solver works on the periodic interval
% 0 <= x < 1 with x=s/L, tau=v0*t/L, u=E_1/A and h=Z*H_2/A.
real L = 1.0;                        % Physical period of the domain in metres.
real A = 1.0e8;                      % Peak initial electric field in V/m.
real epsilon0 = 8.8541878188e-12;     % Vacuum permittivity in F/m.
real mu0 = 1.25663706127e-6;          % Vacuum permeability in H/m.
real relative_permittivity = 2.25;   % Dimensionless linear dielectric constant.
real v0 = 1.0/sqrt(epsilon0*mu0*relative_permittivity);  % Linear wave speed, m/s.
real Z = sqrt(mu0/(epsilon0*relative_permittivity));    % Linear impedance, ohms.

% The Kerr run uses rho below. The linear run sets rho to zero. Both titles
% display their run's rho. chi3 is the corresponding dimensional susceptibility.
real nonlinear_rho = 0.5;
real chi3 = nonlinear_rho*relative_permittivity/(A*A);  % m^2/V^2.
real requested_final_tau = 0.75;     % Desired end time in solver units.
real playback_seconds = 10.0;        % Movie display duration in seconds.
real cfl = 0.4;                     % Rusanov time-step safety factor.
real roundoff = 2.220446049250313e-16;
assert(nonlinear_rho >= 0.0 && requested_final_tau > 0.0,
    "Use a nonnegative Kerr coefficient and a positive requested final time");

% Exact characteristics satisfy x=xi+tau*c(F(xi)). They first intersect at
% tau=1/max(-d c(F(xi))/d xi). For F=sin(2*pi*xi), let a=3*rho and u=F^2.
% The maximum of sqrt(u*(1-u))/(1+a*u)^(3/2) occurs at
% u=1/(1+a+sqrt(1+a+a^2)). Keep 20 percent headroom before crossing so the
% exact reference stays single valued on every grid. Use the same endpoint
% for the linear and Kerr runs. Physical time is final_tau*L/v0.
real final_tau = requested_final_tau;
if (nonlinear_rho > 0.0) {
    % Scale the formula by 1+a so it needs neither a*a nor a reciprocal
    % crossing time when a weak Kerr term leaves the requested interval safe.
    real b = (1.0/3.0)/(nonlinear_rho + 1.0/3.0);
    real denominator = 1.0 + sqrt(1.0 - b*(1.0-b));
    real u_peak = b/denominator;
    real scale = 1.0 + (1.0-b)/denominator;
    real peak_compression = 6.0*acos(-1.0)*(nonlinear_rho*sqrt(u_peak*(1.0-u_peak)))/(scale*sqrt(scale));
    if (peak_compression > 0.80/requested_final_tau) {
        real crossing_tau = 1.0/peak_compression;
        final_tau = 0.80*crossing_tau;
        display("Exact-reference window adjusted. Requested tau, used tau, first crossing tau:",
            requested_final_tau, final_tau, crossing_tau);
    }
}
display("Final simulated time (s):", final_tau*L/v0);

% Four-point Gauss–Legendre quadrature checks the eight-point cell averages.
% Both rules use nodes on [-1,1], mapped to each finite-volume cell.
matrix gauss4_nodes = [-0.8611363115940526, -0.3399810435848563,
                       0.3399810435848563, 0.8611363115940526];
matrix gauss4_weights = [0.3478548451374539, 0.6521451548625461,
                         0.6521451548625461, 0.3478548451374539];
matrix gauss8_nodes = [-0.9602898564975363, -0.7966664774136267, -0.5255324099163290,
                       -0.1834346424956498, 0.1834346424956498, 0.5255324099163290,
                       0.7966664774136267, 0.9602898564975363];
matrix gauss8_weights = [0.1012285362903763, 0.2223810344533745, 0.3137066458778873,
                         0.3626837833783620, 0.3626837833783620, 0.3137066458778873,
                         0.2223810344533745, 0.1012285362903763];

function matrix initial_electric(matrix x) {
    return sin((2.0*acos(-1.0))*x);
}

% G'(u)=sqrt(1+3*rho*u^2). Setting h=G(u) selects the right-going wave.
function matrix right_going_magnetic(matrix u, real rho) {
    if (rho == 0.0) {
        return u;
    }
    real scale = sqrt(3.0*rho);
    return 0.5*(u.*sqrt(1.0 + (3.0*rho)*(u.*u)) + asinh(scale*u)/scale);
}

% The typed arrays hold one algebra element per cell. Apply the material law
% as an ordered Clifford product at each quadrature point before averaging.
function record initial_cells(matrix centres, real dx, real rho,
                              matrix nodes, matrix weights) {
    matrix mean_D = zeros(1, numel(centres))*C.e1;
    matrix mean_H = zeros(1, numel(centres))*C.e2;
    for (q = 1:numel(nodes)) {
        matrix x = centres + (0.5*dx)*nodes(q);
        matrix u = initial_electric(x);
        matrix E = u*C.e1;
        matrix D = E + rho*((E.*E).*E);
        matrix H = right_going_magnetic(u, rho)*C.e2;
        mean_D = mean_D + (0.5*weights(q))*D;
        mean_H = mean_H + (0.5*weights(q))*H;
    }
    return options(D=mean_D, H=mean_H);
}

function record solve_wave(integer N, matrix times, real rho, real cfl, element<C> J,
                           matrix nodes, matrix weights) {
    matrix faces = (0:N)/N;
    matrix centres = ((0:(N-1)) + 0.5)/N;
    record initial = initial_cells(centres, 1.0/N, rho, nodes, weights);
    % The speed c(u)=1/sqrt(1+3*rho*u^2) has the common upper bound 1.
    % The two algebra-valued fields are advanced by Studio's Rusanov solver.
    return pdeflux(maxwell_flux, faces, initial,
        options(times=times, speed=1.0, cfl=cfl, order=2, parameters=options(rho=rho, J=J)));
}

% The characteristic reference is calculated independently of pdeflux.
% Find xi in the unwrapped interval [x-tau,x]. The sine remains periodic.
% Independent pointwise characteristic reference, batched in the native
% checker/runner to keep the denser movie reference inexpensive.
native function matrix<1,128> characteristic_block(matrix<1,128> x, real tau, real rho, real iterations, real valid_points) {
    real wave_number = 2.0*acos(-1.0);
    for (sample_index = 1:128) {
        if (sample_index > valid_points) {
            break;
        }
        real point = x(sample_index);
        real xi = point - 0.5*tau;
        real half_width = 0.5*tau;
        real completed = 0.0;
        while (completed < iterations) {
            real profile = sin(wave_number*xi);
            real residual = xi + tau/sqrt(1.0+3.0*rho*profile*profile) - point;
            half_width = 0.5*half_width;
            completed = completed + 1.0;
            if (residual > 0.0) {
                xi = xi - half_width;
            } else if (residual < 0.0) {
                xi = xi + half_width;
            }
        }
        x(sample_index) = sin(wave_number*xi);
    }
    return x;
}
function matrix exact_electric(matrix x, real tau, real rho, real iterations) {
    if (tau == 0.0 || rho == 0.0) {
        return initial_electric(x - tau);
    }
    integer count = numel(x);
    matrix padded = x;
    integer blocks = numel(1:128:count);
    integer extra = 128*blocks - count;
    if (extra > 0) {
        padded = [x, zeros(1, extra)];
    }
    matrix electric = zeros(1,numel(padded));
    for (start = 1:128:numel(padded)) {
        matrix block = padded(start:(start+127));
        electric(start:(start+127)) = characteristic_block(block, tau, rho, iterations, min(128.0, count-start+1));
    }
    return electric(1:count);
}

function matrix point_displacement(matrix u, real rho) {
    return u + rho*((u.*u).*u);
}

function [matrix mean_d, matrix mean_h] exact_cells(matrix centres, real dx, real tau,
                                                    real rho, matrix nodes, matrix weights, real iterations) {
    matrix mean_d = zeros(1, numel(centres));
    matrix mean_h = zeros(1, numel(centres));
    for (q = 1:numel(nodes)) {
        matrix x = centres + (0.5*dx)*nodes(q);
        matrix u = exact_electric(x, tau, rho, iterations);
        mean_d = mean_d + (0.5*weights(q))*point_displacement(u, rho);
        mean_h = mean_h + (0.5*weights(q))*right_going_magnetic(u, rho);
    }
    return mean_d, mean_h;
}

% Compare electric fields recovered from mean displacements. The nonlinear
% inverse and the cell average do not commute.
function matrix recover_electric(matrix d, real rho) {
    if (rho == 0.0) {
        return d;
    }
    real scale = sqrt(3.0*rho);
    matrix u = (2.0/scale)*sinh(asinh((1.5*scale)*d)/3.0);
    matrix residual = max(max(abs(point_displacement(u, rho) - d)));
    matrix scale_d = max(max(abs(d)));
    assert(residual(1) <= 1.0e-12*max(1.0, scale_d(1)),
        "The Kerr constitutive inverse failed its residual check");
    return u;
}

function matrix error_norms(matrix u, matrix h, matrix exact_d, matrix exact_h, real rho) {
    matrix error_u = abs(u - recover_electric(exact_d, rho));
    matrix error_h = abs(h - exact_h);
    matrix e_l1 = mean(error_u);
    matrix e_max = max(error_u);
    matrix h_l1 = mean(error_h);
    matrix h_max = max(error_h);
    return [e_l1(1), e_max(1), h_l1(1), h_max(1)];
}

function real check_conservation(matrix coefficient_drift, matrix initial_norm, integer steps, integer cells, real eps) {
    matrix drift = abs(coefficient_drift);
    real accumulation_allowance = 64.0*eps*(cells + steps + 1);
    for (coefficient = 1:numel(drift)) {
        assert(drift(coefficient) <= accumulation_allowance*initial_norm(coefficient),
            "A real basis coefficient lost periodic conservation");
    }
    matrix peak = max(drift);
    return peak(1);
}

function real check_polarisation(matrix samples, integer active, integer width, real eps) {
    real leakage = 0.0;
    for (coefficient = 1:width) {
        if (coefficient != active) {
            matrix cols = coefficient:width:size(samples, 2);
            matrix peak = max(max(abs(samples(:, cols))));
            leakage = max(leakage, peak(1));
        }
    }
    matrix field_peak = max(max(abs(samples)));
    assert(leakage <= 128.0*eps*max(1.0, field_peak(1)),
        "A wave field left its invariant Clifford polarisation");
    return leakage;
}

% Solve the two material laws on each grid. The coarse grids save endpoints
% only. The finest grid saves 65 evenly spaced times for the synchronized movie.
matrix sizes = [64, 128, 256];
integer movie_frames = 65;
integer finest_cells = 256;
matrix movie_times = linspace(0.0, final_tau, movie_frames);
% The exact movie line uses actual cell centres, including every marker and
% both cells next to the seam. The solver keeps all 256 cells in every frame.
matrix movie_reference_columns = [1:4:finest_cells, finest_cells];
integer movie_reference_count = numel(movie_reference_columns);
matrix final_grid = ((0:(finest_cells - 1)) + 0.5)/finest_cells;
matrix linear_fields = zeros(movie_frames, finest_cells);
matrix nonlinear_fields = zeros(movie_frames, finest_cells);
matrix linear_reference = zeros(movie_frames, movie_reference_count);
matrix nonlinear_reference = zeros(movie_frames, movie_reference_count);
matrix final_linear_exact = zeros(1, finest_cells);
matrix final_nonlinear_exact = zeros(1, finest_cells);
matrix convergence_electric = zeros(3, 2);
matrix convergence_rows = zeros(6, 19);
display("Cl(3,0) finite-volume Maxwell–Kerr benchmark");
display("Physical v0 (m/s), Z (ohm), Kerr chi^(3) (m^2/V^2):", v0, Z, chi3);

for (case_index = 1:2) {
    real rho = (case_index - 1)*nonlinear_rho;
    for (level = 1:3) {
        integer N = numel(1:sizes(level));
        matrix times = [0.0, final_tau];
        if (N == finest_cells) {
            times = movie_times;
        }
        record result = solve_wave(N, times, rho, cfl, J, gauss8_nodes, gauss8_weights);
        assert(numel(result.t) == numel(times) && result.t(end) == final_tau,
            "pdeflux must retain all requested times, including the endpoint");
        record result_D = result.fields.D;
        record result_H = result.fields.H;
        assert(result_D.components == 8 && result_H.components == 8,
            "pdeflux must preserve the complete Cl(3,0) coefficient layouts");
        matrix centres = reshape(result.x, 1, N);
        matrix d = result_D.coefficients(:, 2:8:(8*N));
        matrix h = result_H.coefficients(:, 3:8:(8*N));
        matrix u = recover_electric(d, rho);
        real leak_D = check_polarisation(result_D.coefficients, 2, 8, roundoff);
        real leak_H = check_polarisation(result_H.coefficients, 3, 8, roundoff);
        real drift_D = check_conservation(result_D.conservation_drift,
            result_D.initial_integral_absolute, result.steps, N, roundoff);
        real drift_H = check_conservation(result_H.conservation_drift,
            result_H.initial_integral_absolute, result.steps, N, roundoff);

        [matrix initial_d8, matrix initial_h8] = exact_cells(
            centres, 1.0/N, 0.0, rho, gauss8_nodes, gauss8_weights, 42);
        [matrix initial_d4, matrix initial_h4] = exact_cells(
            centres, 1.0/N, 0.0, rho, gauss4_nodes, gauss4_weights, 42);
        matrix initial_delta = max([abs(initial_d8 - initial_d4), abs(initial_h8 - initial_h4)]);
        matrix initial_error_d = max(abs(d(1, :) - initial_d8));
        matrix initial_error_h = max(abs(h(1, :) - initial_h8));
        matrix initial_scale_d = max(abs(initial_d8));
        matrix initial_scale_h = max(abs(initial_h8));
        assert(initial_error_d(1) <= 128.0*roundoff*max(1.0,initial_scale_d(1)) &&
               initial_error_h(1) <= 128.0*roundoff*max(1.0,initial_scale_h(1)),
            "The first native sample must preserve the quadrature-averaged initial fields");
        [matrix final_d8, matrix final_h8] = exact_cells(
            centres, 1.0/N, final_tau, rho, gauss8_nodes, gauss8_weights, 42);
        [matrix final_d4, matrix final_h4] = exact_cells(
            centres, 1.0/N, final_tau, rho, gauss4_nodes, gauss4_weights, 42);
        matrix errors = error_norms(u(end, :), h(end, :), final_d8, final_h8, rho);
        matrix errors4 = error_norms(u(end, :), h(end, :), final_d4, final_h4, rho);
        % Check how sensitive the measured errors are to quadrature. The
        % coarse grid may resolve the reference poorly when the wave steepens.
        matrix norms_delta = abs(errors - errors4);
        matrix maximum_norm_delta = max(norms_delta);
        real quadrature_delta = max(maximum_norm_delta(1), initial_delta(1));
        real relative_quadrature_change = 0.0;
        for (metric = 1:4) {
            relative_quadrature_change = max(relative_quadrature_change,
                norms_delta(metric)/max(errors(metric),roundoff));
        }
        if (relative_quadrature_change > 1.0e-4) {
            display("Reference quadrature diagnostic (case, cells, maximum relative change in measured errors):",
                case_index, N, relative_quadrature_change);
        }

        integer row = 3*(case_index - 1) + level;
        matrix orders = zeros(1, 4);
        if (level > 1) {
            % Report measured order. Leave a zero entry if either grid's
            % error vanishes at working precision.
            for (metric = 1:4) {
                real coarse_error = convergence_rows(row-1, 8+metric);
                real fine_error = errors(metric);
                if (coarse_error > 0.0 && fine_error > 0.0) {
                    orders(metric) = log2(coarse_error) - log2(fine_error);
                }
            }
            if (orders(1) <= 1.4 || orders(2) <= 0.0 || orders(3) <= 1.4 || orders(4) <= 0.0) {
                display("Refinement diagnostic: benchmark order targets were not met (case, cells):",
                    case_index, N);
            }
        }
        convergence_electric(level, case_index) = errors(1);
        convergence_rows(row, :) = [
            case_index, rho, N, final_tau*L/v0, result.steps, result.min_dt, result.max_dt,
            result.max_cfl, errors, orders, drift_D, drift_H, quadrature_delta
        ];
        display("Case, cells, steps, normalized L1/max errors (E, H), orders, drift, leakage:",
            case_index, N, result.steps, errors, orders, drift_D, drift_H, leak_D, leak_H);
        if (N == finest_cells) {
            final_grid = centres;
            matrix references = zeros(movie_frames, movie_reference_count);
            references(1, :) = recover_electric(initial_d8(movie_reference_columns), rho);
            references(movie_frames, :) = recover_electric(final_d8(movie_reference_columns), rho);
            % Use four-point quadrature for the movie overlay. Thirty bisections
            % bound xi's error below 2.4e-10 throughout the movie.
            for (sample = 2:(movie_frames-1)) {
                [matrix reference_d, matrix reference_h] = exact_cells(
                    centres(movie_reference_columns), 1.0/N, result.t(sample), rho, gauss4_nodes, gauss4_weights, 30);
                references(sample, :) = recover_electric(reference_d, rho);
            }
            if (case_index == 1) {
                linear_fields = u;
                final_linear_exact = recover_electric(final_d8, rho);
                linear_reference = references;
            } else {
                nonlinear_fields = u;
                final_nonlinear_exact = recover_electric(final_d8, rho);
                nonlinear_reference = references;
            }
        }
    }
}

% Case 1 denotes the linear wave and Case 2 denotes the Kerr wave.
% Step sizes are in tau. Finest-grid movie times are sampled in a single solve.
string csv_header = "case,rho,cells,final_time_s,steps,min_dtau,max_dtau,max_cfl,u_l1,u_max,h_l1,h_max,order_u_l1,order_u_max,order_h_l1,order_h_max,max_abs_D_conservation_drift,max_abs_H_conservation_drift,quadrature_delta";
writematrix(convergence_rows, "wave-convergence.csv", options(header=csv_header));


% The endpoint is filled by periodic interpolation between the two adjacent
% cell centres. Compare exact and numerical values at those same centres.
function matrix periodic_display(matrix values) {
    real boundary = 0.5*(values(1) + values(end));
    return [boundary, values, boundary];
}

function void wave_profile_axes(real span_length, real display_amplitude) {
    axis([0, span_length, -1.15*display_amplitude, 1.15*display_amplitude]);
    xlabel("$s$ (m)");
    ylabel("$E_1$ ($10^{8}\\,\\mathrm{V/m}$)");
    grid("on");
}

% Batch orange diamonds at spaced cell centres in one mesh plotting action.
function void wave_movie_markers(matrix positions, matrix values,
                                 real span_length, real display_amplitude) {
    matrix columns = 9:16:size(positions, 2);
    integer count = numel(columns);
    matrix vertices = zeros(4*count, 2);
    matrix triangles = zeros(2*count, 3);
    real dx = 0.013*span_length;
    real dy = 0.039*display_amplitude;
    for (point = 1:count) {
        integer base = 4*(point-1);
        real x = positions(columns(point));
        real y = values(columns(point));
        vertices(base+1, :) = [x-dx, y];
        vertices(base+2, :) = [x, y-dy];
        vertices(base+3, :) = [x+dx, y];
        vertices(base+4, :) = [x, y+dy];
        triangles(2*point-1, :) = [base+1, base+2, base+3];
        triangles(2*point, :) = [base+1, base+3, base+4];
    }
    record points_mesh = options(
        format="PentarnionSurfaceMesh-v1", vertices=vertices, triangles=triangles,
        boundary_tags=zeros(0, 3), embedding_dimension=2, coordinate_kind="real",
        gamma=0.0, metric_kind="induced_euclidean", source="pdeflux cell-average markers",
        cache_key=""
    );
    meshplot(points_mesh);
}

% The native finite-volume sample at each selected cell centre is an orange
% marker. The exact and initial curves use the same cell-average convention.
function void wave_profile_panel(matrix positions, matrix initial, matrix reference,
                                matrix numerical, real span_length, real display_amplitude) {
    matrix padded_positions = [0, positions, span_length];
    hold("off");
    plot(padded_positions, periodic_display(initial));
    hold("on");
    plot(padded_positions, periodic_display(reference));
    wave_movie_markers(positions, numerical, span_length, display_amplitude);
    hold("off");
    plotstyle(options(font_family="serif", font_size=12, line_width=2.2,
        colors=[0.63, 0.66, 0.69; 0.10, 0.34, 0.58; 0.71, 0.31, 0.16],
        context_visible=false, title_near_axes=true));
    wave_profile_axes(span_length, display_amplitude);
    % The legend centre is measured from the lower-left corner of the axes.
    legend("Initial", "Exact", "pdeflux",
        options(position=[0.41, 0.15], columns=1, font_size=7, box=1));
}

function void wave_render_profiles(matrix grid_x, matrix linear, matrix nonlinear,
                                   matrix exact_linear, matrix exact_nonlinear,
                                   real span_length, real amplitude, real rho) {
    matrix positions = span_length*grid_x;
    real display_amplitude = amplitude/1.0e8;
    figure(51, "Name", "Clifford wave profiles", "NumberTitle", "off");
    clf;
    subplot(1, 2, 1);
    wave_profile_panel(positions, display_amplitude*linear(1, :),
        display_amplitude*exact_linear(end, :), display_amplitude*linear(end, :),
        span_length, display_amplitude);
    title("Linear propagation  ($\\rho=0$)");
    subplot(1, 2, 2);
    wave_profile_panel(positions, display_amplitude*nonlinear(1, :),
        display_amplitude*exact_nonlinear(end, :), display_amplitude*nonlinear(end, :),
        span_length, display_amplitude);
    title("Kerr propagation ($\\rho={}$)", "Value", rho);
    exportgraphics("figures/1D-clifford-wave-profiles-paper.png",
        options(width_cm=23, height_cm=9.5, dpi=220, layout="compact", overwrite=1, create_directory=1));
}

function void wave_render_convergence(matrix errors) {
    % A zero measured error has no logarithm. Use a display floor for this
    % plot only. The CSV preserves the original measured values.
    for (row = 1:size(errors,2)) {
        for (level = 1:size(errors,1)) {
            errors(level,row) = max(errors(level,row),1.0e-16);
        }
    }
    matrix horizontal = [6, 7, 8];
    matrix linear = errors(:, 1);
    matrix nonlinear = errors(:, 2);
    matrix second_order = (0.58*linear(1))./[1, 4, 16];
    figure(52, "Name", "Clifford wave convergence", "NumberTitle", "off");
    clf;
    hold("off");
    plot(horizontal, log10(linear));
    hold("on");
    plot(horizontal, log10(nonlinear));
    plot(horizontal, log10(second_order));
    hold("off");
    plotstyle(options(font_family="serif", font_size=13, line_width=2.25,
        colors=[0.10, 0.34, 0.58; 0.71, 0.31, 0.16; 0.52, 0.56, 0.61],
        context_visible=false, title_near_axes=true, legend_location="northeast", legend_box=0));
    legend("Linear", "Kerr", "Order 2", options(font_size=11, columns=1));
    title("Electric-field convergence");
    xlabel("$\\log_2 N$  ($N=64,128,256$)");
    ylabel("$\\log_{10}$ of normalized $L^1$ error in $E_1$");
    xlim([5.8, 8.2]);
    grid("on");
    exportgraphics("figures/1D-clifford-wave-convergence.png",
        options(width_cm=16, height_cm=10, dpi=220, overwrite=1, create_directory=1));
}

function void wave_movie_panel(matrix grid_s, matrix reference_s, matrix exact, matrix computed,
                               real span_length, real display_amplitude, integer time_ps,
                               integer frame_index) {
    matrix reference_positions = [0, reference_s, span_length];
    matrix computed_positions = [0, grid_s, span_length];
    matrix displayed_computed = display_amplitude*periodic_display(computed);
    matrix displayed_exact = display_amplitude*periodic_display(exact);
    hold("off");
    plot(computed_positions, displayed_computed);
    hold("on");
    plot(reference_positions, displayed_exact);
    wave_movie_markers(grid_s, display_amplitude*computed, span_length, display_amplitude);
    if (frame_index == 1) {
        plotstyle(options(font_family="serif", font_size=12, line_width=2.2,
            colors=[0.71, 0.31, 0.16; 0.10, 0.34, 0.58; 0.71, 0.31, 0.16],
            context_visible=false, title_near_axes=true));
        wave_profile_axes(span_length, display_amplitude);
        legend("Studio (pdeflux)", "Exact (characteristics)",
            options(location="outside", columns=2, font_size=11, box=0));
    }
    caption("$t = {}\\,\\mathrm{ps}$", "Value", time_ps);
}

function void wave_render_movie(matrix grid_x, matrix exact_grid_x, matrix linear, matrix nonlinear,
                                 matrix exact_linear, matrix exact_nonlinear,
                                 matrix times, real span_length, real amplitude, real speed,
                                 real rho, real duration) {
    integer frames = size(linear, 1);
    assert(frames == 65 && numel(times) == 65);
    % The solver samples tau, which is converted to seconds below. Playback
    % uses a separate frame rate so all 65 samples occupy duration seconds.
    real fps = frames/duration;
    matrix positions = span_length*grid_x;
    matrix reference_positions = span_length*exact_grid_x;
    real display_amplitude = amplitude/1.0e8;
    figure(53, "Name", "Clifford wave playback", "NumberTitle", "off");
    clf;
    record recording = moviecreate(53, options(fps=fps, max_frames=frames));
    for (frame = 1:frames) {
        real seconds = times(frame)*span_length/speed;
        integer time_units = numel(0:floor(1.0e12*seconds+0.5))-1;
        subplot(1, 2, 1);
        wave_movie_panel(positions, reference_positions, exact_linear(frame, :), linear(frame, :),
            span_length, display_amplitude, time_units, frame);
        if (frame == 1) {
            title("Linear propagation  ($\\rho=0$)");
        }
        subplot(1, 2, 2);
        wave_movie_panel(positions, reference_positions, exact_nonlinear(frame, :), nonlinear(frame, :),
            span_length, display_amplitude, time_units, frame);
        if (frame == 1) {
            title("Kerr propagation ($\\rho={}$)", "Value", rho);
        }
        moviecapture(recording);
    }
    record captured = movieinfo(recording);
    assert(captured.frames == frames && abs(captured.duration_seconds - duration) < 1e-9);
    record capabilities = uicapabilities();
    if (capabilities.mp4) {
        record saved = movieexport(recording, "movies/1D-clifford-wave.mp4",
            options(format="mp4", width=1200, height=570, fps=fps, overwrite=1, create_directory=1));
        assert(saved.frames == frames && abs(saved.duration_seconds - duration) < 1e-9);
        display("Exported wave movie", saved.format, saved.frames, saved.path);
    } else {
        record saved = movieexport(recording, "movies/1D-clifford-wave.avi",
            options(format="avi", width=960, height=450, fps=fps, overwrite=1, create_directory=1));
        assert(saved.frames == frames && abs(saved.duration_seconds - duration) < 1e-9);
        display("Exported wave movie", saved.format, saved.frames, saved.path);
    }
    movieclose(recording);
}

wave_render_profiles(final_grid, linear_fields, nonlinear_fields, final_linear_exact, final_nonlinear_exact, L, A, nonlinear_rho);
wave_render_convergence(convergence_electric);
wave_render_movie(final_grid, final_grid(movie_reference_columns), linear_fields, nonlinear_fields, linear_reference,
    nonlinear_reference, movie_times, L, A, v0, nonlinear_rho, playback_seconds);
