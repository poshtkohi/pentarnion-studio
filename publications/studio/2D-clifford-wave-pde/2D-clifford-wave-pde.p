% Periodic planar Maxwell–Kerr waves in Cl(3,0), Section 5.1.
% The square has period L in each direction. Studio advances cell means of
% D = d1 e1 + d2 e2 and h = Z H3/A in x=s1/L, y=s2/L, tau=v0*t/L.
close("all");
clc;
clear;
parlimits(options(operations=100000000));

algebra C = builtin_algebra("clifford", options(p=3, q=0));
element<C> J = C.e1*C.e2;
assert(C.e1*J == C.e2 && C.e2*J == -C.e1);

% In the planar vector sector E*E = |E|^2 C.one. The Kerr law
% D = E + rho*((E*E)*E) has a radial inverse for rho >= 0. Newton's
% correction remains parallel to D. The starting value is an upper bound
% on |E|; the stopping residual is relative to the supplied |D|.
native function [element<C> flux_D, real flux_h] maxwell_flux_2d(
    real tau, real x, real y, real nx, real ny, element<C> D, real h,
    real rho, element<C> rotated_x, element<C> rotated_y
) {
    real d1 = coeff(D,1);
    real d2 = coeff(D,2);
    real inverse_scale = 1.0;
    if (rho > 0.0) {
        real displacement_squared = d1*d1 + d2*d2;
        if (displacement_squared > 0.0) {
            real displacement = sqrt(displacement_squared);
            real electric = displacement;
            real cubic_weight = rho*displacement_squared;
            if (cubic_weight > 1.0) {
                electric = displacement/exp(log(cubic_weight)/3.0);
            }
            real tolerance = 1.0e-13*displacement;
            while (true) {
                real weighted_square = rho*electric*electric;
                real residual = (1.0 + weighted_square)*electric - displacement;
                if (abs(residual) <= tolerance) {
                    break;
                }
                electric = electric - residual/(1.0 + 3.0*weighted_square);
            }
            inverse_scale = electric/displacement;
        }
    }
    % For n = nx e1 + ny e2, bilinearity gives r = n J. The products
    % e1 J and e2 J are supplied once by the solver call below.
    element<C> rotated = nx*rotated_x + ny*rotated_y;
    % Scalar projection of E*r in the planar Cl(3,0) vector sector.
    real electric_projection = inverse_scale*(d1*coeff(rotated,1) + d2*coeff(rotated,2));
    return h*rotated, electric_projection;
}

function record solve_fields(integer Nx, integer Ny, matrix times, matrix d1,
                             matrix d2, matrix h, real rho, real cfl) {
    matrix x_faces = (0:Nx)/Nx;
    matrix y_faces = (0:Ny)/Ny;
    matrix D = d1*C.e1 + d2*C.e2;
    record initial = options(D=D, h=h);
    element<C> plane = C.e1*C.e2;
    % The common directional wave-speed bound is 1. The unsplit periodic
    % Rusanov update uses dt*(1/dx+1/dy) <= cfl and SSPRK2 (order=2).
    return pdeflux(maxwell_flux_2d, x_faces, y_faces, initial,
        options(times=times, speed=1.0, cfl=cfl, order=2, max_seconds=300,
            parameters=options(rho=rho, rotated_x=C.e1*plane, rotated_y=C.e2*plane)));
}

% The physical constants match the 1D Clifford example. A is the peak
% electric field in V/m, and Z is the linear wave impedance in ohms.
real L = 1.0;
real A = 1.0e8;
real epsilon0 = 8.8541878188e-12;
real mu0 = 1.25663706127e-6;
real relative_permittivity = 2.25;
real v0 = 1.0/sqrt(epsilon0*mu0*relative_permittivity);
real Z = sqrt(mu0/(epsilon0*relative_permittivity));
real nonlinear_rho = 0.5;
real cfl = 0.4;
real roundoff = 2.220446049250313e-16;
real wave_number = 2.0*acos(-1.0);
real angular_frequency = sqrt(2.0)*wave_number;
real standing_period = wave_number/angular_frequency;
real standing_paper_tau = standing_period/8.0;
assert(nonlinear_rho > 0.0, "Use a positive Kerr coefficient for the diagonal benchmark");

% For a right-going sine, crossing occurs where the derivative of the
% characteristic speed has the most negative value. Use the scaled formula
% from the 1D example for the maximum; diagonal speed is sqrt(2) times faster.
real b = (1.0/3.0)/(nonlinear_rho + 1.0/3.0);
real denominator = 1.0 + sqrt(1.0 - b*(1.0-b));
real peak_u_squared = b/denominator;
real scale = 1.0 + (1.0-b)/denominator;
real peak_compression = 3.0*wave_number*(nonlinear_rho*sqrt(peak_u_squared*(1.0-peak_u_squared)))/(scale*sqrt(scale));
real kerr_crossing_tau = 1.0/(sqrt(2.0)*peak_compression);
real kerr_final_tau = min(0.75, 0.80*kerr_crossing_tau);
display("Cl(3,0) planar Maxwell–Kerr benchmarks. v0 (m/s), Z (ohms):", v0, Z);
display("Standing-wave period, Kerr first crossing, Kerr endpoint (normalized time):",
    standing_period, kerr_crossing_tau, kerr_final_tau);

function matrix cell_centres(integer N) {
    return ((0:(N-1)) + 0.5)/N;
}

function real sinc_factor(real z) {
    if (z == 0.0) {
        return 1.0;
    }
    return sin(z)/z;
}

% Products of trigonometric modes average independently in x and y. The
% outer products below give one row per y cell and one column per x cell.
function record exact_standing(integer Nx, integer Ny, real tau) {
    real wave_number = 2.0*acos(-1.0);
    real angular_frequency = sqrt(2.0)*wave_number;
    matrix x_phase = wave_number*cell_centres(Nx);
    matrix y_phase = wave_number*cell_centres(Ny);
    real average_factor = sinc_factor(wave_number/(2.0*Nx))*sinc_factor(wave_number/(2.0*Ny));
    real electric_factor = average_factor*sin(angular_frequency*tau)/sqrt(2.0);
    real magnetic_factor = average_factor*cos(angular_frequency*tau);
    if (tau == 0.0 || tau == wave_number/angular_frequency) {
        electric_factor = 0.0;
        magnetic_factor = average_factor;
    }
    matrix d1 = -electric_factor*(transpose(sin(y_phase))*cos(x_phase));
    matrix d2 = electric_factor*(transpose(cos(y_phase))*sin(x_phase));
    matrix h = magnetic_factor*(transpose(cos(y_phase))*cos(x_phase));
    return options(d1=d1, d2=d2, h=h, u1=d1, u2=d2);
}

function record solve_standing(integer Nx, integer Ny, matrix times, real cfl) {
    record initial = exact_standing(Nx, Ny, 0.0);
    return solve_fields(Nx, Ny, times, initial.d1, initial.d2, initial.h, 0.0, cfl);
}

% Tensor-product Gauss–Legendre averages use the same rule for both axes.
% The 12-point rule supplies the reference, and the 8-point rule provides
% an independent quadrature-order check at the same phase and time.
matrix gauss8_nodes = [-0.9602898564975363, -0.7966664774136267, -0.5255324099163290,
                       -0.1834346424956498, 0.1834346424956498, 0.5255324099163290,
                        0.7966664774136267, 0.9602898564975363];
matrix gauss8_weights = [0.1012285362903763, 0.2223810344533745, 0.3137066458778873,
                         0.3626837833783620, 0.3626837833783620, 0.3137066458778873,
                         0.2223810344533745, 0.1012285362903763];
matrix gauss12_nodes = [-0.9815606342467192, -0.9041172563704749, -0.7699026741943047,
                        -0.5873179542866175, -0.3678314989981802, -0.1252334085114689,
                         0.1252334085114689, 0.3678314989981802, 0.5873179542866175,
                         0.7699026741943047, 0.9041172563704749, 0.9815606342467192];
matrix gauss12_weights = [0.04717533638651183, 0.1069393259953184, 0.1600783285433462,
                          0.2031674267230659, 0.2334925365383548, 0.2491470458134028,
                          0.2491470458134028, 0.2334925365383548, 0.2031674267230659,
                          0.1600783285433462, 0.1069393259953184, 0.04717533638651183];

% Find the pre-crossing root on the unwrapped phase interval
% [q-sqrt(2)*tau,q]. Newton iterations keep a monotone bracket, with bisection
% whenever a Newton step would leave it. This reference uses no solver data.
native function matrix<1,128> diagonal_characteristics(matrix<1,128> phase,
    real tau, real rho, real valid_points) {
    real wave_number = 2.0*acos(-1.0);
    real travel = sqrt(2.0)*tau;
    for (index = 1:128) {
        if (index > valid_points) {
            break;
        }
        real q = phase(index);
        real left = q - travel;
        real right = q;
        real xi = 0.5*(left + right);
        for (iteration = 1:44) {
            real angle = wave_number*xi;
            real U = sin(angle);
            real speed_factor = 1.0 + 3.0*rho*U*U;
            real speed_root = sqrt(speed_factor);
            real residual = xi + travel/speed_root - q;
            if (abs(residual) <= 1.0e-15) {
                break;
            }
            if (residual > 0.0) {
                right = xi;
            } else {
                left = xi;
            }
            real derivative = 1.0 - (3.0*rho*travel*wave_number*U*cos(angle))/(speed_factor*speed_root);
            real proposal = xi - residual/derivative;
            if (proposal <= left || proposal >= right) {
                proposal = 0.5*(left + right);
            }
            xi = proposal;
        }
        phase(index) = sin(wave_number*xi);
    }
    return phase;
}

function matrix exact_diagonal_electric(matrix phase, real tau, real rho) {
    if (tau == 0.0 || rho == 0.0) {
        real wave_number = 2.0*acos(-1.0);
        return sin(wave_number*(phase - sqrt(2.0)*tau));
    }
    integer count = numel(phase);
    integer blocks = numel(1:128:count);
    integer extra = 128*blocks - count;
    matrix padded = phase;
    if (extra > 0) {
        padded = [phase, zeros(1, extra)];
    }
    matrix electric = zeros(1, numel(padded));
    for (start = 1:128:numel(padded)) {
        matrix block = padded(start:(start+127));
        electric(start:(start+127)) = diagonal_characteristics(block, tau, rho, min(128.0, count-start+1));
    }
    return electric(1:count);
}

% G'(U)=sqrt(1+3*rho*U^2) and G(0)=0 selects the right-going mode.
function matrix right_going_magnetic(matrix U, real rho) {
    if (rho == 0.0) {
        return U;
    }
    real coefficient = sqrt(3.0*rho);
    return 0.5*(U.*sqrt(1.0 + (3.0*rho)*(U.*U)) + asinh(coefficient*U)/coefficient);
}

function matrix phase_grid(matrix means, integer Nx, integer Ny) {
    if (Nx != Ny) {
        return reshape(means, Ny, Nx);
    }
    % For Nx=Ny, all centre phases are cyclic shifts of the same Nx values.
    matrix extended = [means, means];
    matrix values = zeros(Ny, Nx);
    for (row = 1:Ny) {
        values(row, :) = extended(row:(row+Nx-1));
    }
    return values;
}

function record exact_kerr(integer Nx, integer Ny, real tau, real rho,
                            matrix nodes, matrix weights) {
    matrix centres = (1:Nx)/Nx;
    boolean square = Nx == Ny;
    boolean half_phase = square && Nx == 2.0*floor(0.5*Nx);
    if (Nx != Ny) {
        [matrix X, matrix Y] = meshgrid(cell_centres(Nx), cell_centres(Ny));
        centres = reshape(X + Y, 1, Nx*Ny);
    }
    if (half_phase) {
        % The characteristic speed is a function of U^2. Shifting q by
        % one half period negates U, D and G(U) exactly.
        centres = centres(1:(Nx/2));
    }
    matrix displacement = zeros(1, numel(centres));
    matrix magnetic = zeros(1, numel(centres));
    for (qy = 1:numel(nodes)) {
        integer first_x = 1;
        if (square) {
            first_x = qy;
        }
        for (qx = first_x:numel(nodes)) {
            matrix phase = centres + 0.5*(nodes(qx)/Nx + nodes(qy)/Ny);
            matrix U = exact_diagonal_electric(phase, tau, rho);
            real weight = 0.25*weights(qx)*weights(qy);
            if (square && qx != qy) {
                % The two off-diagonal quadrature nodes have the same phase.
                weight = 2.0*weight;
            }
            % E=m U with m=(-e1+e2)/sqrt(2); evaluate D and h at each node.
            displacement = displacement + weight*(U + rho*((U.*U).*U));
            magnetic = magnetic + weight*right_going_magnetic(U, rho);
        }
    }
    if (half_phase) {
        displacement = [displacement, -displacement];
        magnetic = [magnetic, -magnetic];
    }
    matrix d = phase_grid(displacement/sqrt(2.0), Nx, Ny);
    matrix h = phase_grid(magnetic, Nx, Ny);
    return options(d1=-d, d2=d, h=h);
}

function record solve_kerr(integer Nx, integer Ny, matrix times, real rho,
                           real cfl, matrix nodes, matrix weights) {
    record initial = exact_kerr(Nx, Ny, 0.0, rho, nodes, weights);
    return solve_fields(Nx, Ny, times, initial.d1, initial.d2, initial.h, rho, cfl);
}

function record solve_benchmark(integer N, matrix times, real rho, real cfl,
                                matrix nodes, matrix weights) {
    if (rho > 0.0) {
        return solve_kerr(N, N, times, rho, cfl, nodes, weights);
    }
    return solve_standing(N, N, times, cfl);
}

function real largest_absolute(matrix values) {
    matrix maximum = max(max(abs(values)));
    return maximum(1);
}

% A closed-form radial inverse gives the E associated with the mean D.
% The magnitude determines one common scale for both vector components.
function [matrix u1, matrix u2] recovery(matrix d1, matrix d2, real rho) {
    if (rho == 0.0) {
        return d1, d2;
    }
    real scale = sqrt(3.0*rho);
    matrix d = sqrt(d1.*d1 + d2.*d2);
    matrix u = (2.0/scale)*sinh(asinh((1.5*scale)*d)/3.0);
    matrix multiplier = 1.0./(1.0 + rho*(u.*u));
    matrix u1 = multiplier.*d1;
    matrix u2 = multiplier.*d2;
    matrix material = 1.0 + rho*(u1.*u1 + u2.*u2);
    real residual = max(largest_absolute(material.*u1 - d1), largest_absolute(material.*u2 - d2));
    assert(residual <= 1.0e-12*max(1.0, largest_absolute(d)),
        "The planar Kerr constitutive inverse failed its residual check");
    return u1, u2;
}

function record sample_components(matrix samples_D, matrix samples_h,
                                  integer sample, integer Nx, integer Ny, real rho) {
    integer first_row = (sample-1)*Ny + 1;
    matrix rows = first_row:(first_row+Ny-1);
    % Each time sample occupies Ny consecutive rows. Along the columns,
    % x varies by cell, with eight Clifford coefficients per D entry.
    matrix d1 = samples_D(rows, 2:8:(8*Nx));
    matrix d2 = samples_D(rows, 3:8:(8*Nx));
    matrix h = samples_h(rows, :);
    [matrix u1, matrix u2] = recovery(d1, d2, rho);
    return options(d1=d1, d2=d2, h=h, u1=u1, u2=u2);
}

% A pure linear wave along either coordinate agrees with the original 1D
% speed-one transport solver. The y wave has the opposite electric basis.
native function real one_direction_flux(real tau, real s, real normal, real amplitude) {
    return normal*amplitude;
}

function void verify_solver(real rho, real cfl) {
    element<C> plane = C.e1*C.e2;
    element<C> test_E = 0.3*C.e1 - 0.5*C.e2;
    element<C> test_D = test_E + rho*((test_E*test_E)*test_E);
    real test_h = 0.8;
    matrix normal_x = [1.0, -1.0, 0.0, 0.0];
    matrix normal_y = [0.0, 0.0, 1.0, -1.0];
    for (direction = 1:4) {
        real nx = normal_x(direction);
        real ny = normal_y(direction);
        [element<C> F_D, real F_h] = maxwell_flux_2d(0.0, 0.0, 0.0, nx, ny, test_D, test_h, rho, C.e1*plane, C.e2*plane);
        element<C> expected_flux_D = test_h*(-ny*C.e1 + nx*C.e2);
        assert(norm2(F_D - expected_flux_D) <= 1.0e-28 && abs(F_h - (-0.5*nx-0.3*ny)) <= 1.0e-13,
            "Normal-flux orientation or radial inversion failed");
    }
    [element<C> zero_D_flux, real zero_h_flux] = maxwell_flux_2d(0.0, 0.0, 0.0, 1.0, 0.0, 0.0*C.e1, 0.0, rho, C.e1*plane, C.e2*plane);
    assert(norm2(zero_D_flux) == 0.0 && zero_h_flux == 0.0, "A resting state must have zero flux");

    integer Nx = 15;
    integer Ny = 23;
    matrix shape = ones(Ny, Nx);
    matrix times = [0.0, 0.17];
    record uniform = solve_fields(Nx, Ny, times, 0.3*shape, -0.5*shape, 0.8*shape, rho, cfl);
    record fixed = sample_components(uniform.fields.D.coefficients, uniform.fields.h.coefficients, 2, Nx, Ny, rho);
    real uniform_error = max(max(largest_absolute(fixed.d1-0.3), largest_absolute(fixed.d2+0.5)),
        largest_absolute(fixed.h-0.8));
    assert(uniform_error <= 1.0e-13, "Periodic evolution changed a spatially uniform state");

    real wave_number = 2.0*acos(-1.0);
    matrix x_initial = sinc_factor(wave_number/(2.0*Nx))*sin(wave_number*cell_centres(Nx));
    matrix y_initial = sinc_factor(wave_number/(2.0*Ny))*sin(wave_number*cell_centres(Ny));
    matrix wave_x = ones(Ny, 1)*x_initial;
    matrix wave_y = transpose(y_initial)*ones(1, Nx);
    matrix zero = zeros(Ny, Nx);
    record along_x = solve_fields(Nx, Ny, times, zero, wave_x, wave_x, 0.0, cfl);
    record along_y = solve_fields(Nx, Ny, times, -wave_y, zero, wave_y, 0.0, cfl);
    % Set the two 1D CFL numbers to reproduce the *time step* of the 2D
    % calculation. This isolates directional reduction from time-step effects.
    real cfl_x = cfl*Nx/(Nx+Ny);
    real cfl_y = cfl*Ny/(Nx+Ny);
    record reference_x = pdeflux(one_direction_flux, (0:Nx)/Nx, x_initial,
        options(times=times, speed=1.0, cfl=cfl_x, order=2));
    record reference_y = pdeflux(one_direction_flux, (0:Ny)/Ny, y_initial,
        options(times=times, speed=1.0, cfl=cfl_y, order=2));
    matrix expected_x = ones(Ny, 1)*reference_x.fields.amplitude.coefficients(2, :);
    matrix expected_y = transpose(reference_y.fields.amplitude.coefficients(2, :))*ones(1, Nx);
    record propagated_x = sample_components(along_x.fields.D.coefficients, along_x.fields.h.coefficients, 2, Nx, Ny, 0.0);
    record propagated_y = sample_components(along_y.fields.D.coefficients, along_y.fields.h.coefficients, 2, Nx, Ny, 0.0);
    real x_residual = max(max(largest_absolute(propagated_x.d1), largest_absolute(propagated_x.d2-expected_x)),
        largest_absolute(propagated_x.h-expected_x));
    real y_residual = max(max(largest_absolute(propagated_y.d1+expected_y), largest_absolute(propagated_y.d2)),
        largest_absolute(propagated_y.h-expected_y));
    assert(x_residual <= 1.0e-12 && y_residual <= 1.0e-12,
        "A directional reduction disagrees with the corresponding 1D solve");
    display("Four normals and resting state passed. Uniform, x-only and y-only maximum differences on 15 x 23:",
        uniform_error, x_residual, y_residual);
}

function matrix error_norms(matrix numerical, matrix exact) {
    matrix component_error = abs(numerical - exact);
    % Equal cell areas and unit total area turn the weighted mean into 1/N.
    matrix average = mean(mean(component_error));
    return [average(1), largest_absolute(component_error)];
}

% On the periodic grid, use centred differences of the adjacent cell means.
% This is a diagnostic for charge balance, independent of the face flux.
function matrix divergence_norms(matrix d1, matrix d2, integer Nx, integer Ny) {
    matrix left = [Nx, 1:(Nx-1)];
    matrix right = [2:Nx, 1];
    matrix below = [Ny, 1:(Ny-1)];
    matrix above = [2:Ny, 1];
    matrix discrete_divergence = 0.5*Nx*(d1(:, right) - d1(:, left))
                               + 0.5*Ny*(d2(above, :) - d2(below, :));
    return error_norms(discrete_divergence, zeros(Ny, Nx));
}

function real inactive_displacement(matrix coefficients, integer Nx) {
    real leakage = 0.0;
    for (basis = 1:8) {
        if (basis != 2 && basis != 3) {
            leakage = max(leakage, largest_absolute(coefficients(:, basis:8:(8*Nx))));
        }
    }
    return leakage;
}

function matrix refinement_orders(matrix coarse, matrix fine) {
    matrix orders = zeros(1, 2);
    for (metric = 1:2) {
        if (coarse(metric) > 0.0 && fine(metric) > 0.0) {
            orders(metric) = log2(coarse(metric)/fine(metric));
        }
    }
    return orders;
}

verify_solver(nonlinear_rho, cfl);

% Run from the same initial state to each comparison time. The count and
% maximum CFL written for each row therefore refer to the reported time.
matrix grid_sizes = [32, 64, 128];
integer standing_paper_size = 128;
matrix standing_paper_centres = cell_centres(standing_paper_size);
matrix standing_exact_h = zeros(standing_paper_size, standing_paper_size);
matrix standing_exact_u1 = zeros(standing_paper_size, standing_paper_size);
matrix standing_exact_u2 = zeros(standing_paper_size, standing_paper_size);
matrix standing_numerical_h = zeros(standing_paper_size, standing_paper_size);
matrix standing_numerical_u1 = zeros(standing_paper_size, standing_paper_size);
matrix standing_numerical_u2 = zeros(standing_paper_size, standing_paper_size);
matrix standing_vector_error = zeros(standing_paper_size, standing_paper_size);
matrix standing_mean_errors = zeros(numel(grid_sizes), 6);
matrix kerr_mean_errors = zeros(numel(grid_sizes), 5);
matrix convergence_rows = zeros(11*numel(grid_sizes), 22);
integer written = 0;

% Case ID 1 is the standing wave at T/8 and T; case ID 2 is the diagonal
% Kerr wave. Component IDs 1 through 5 mean d1, d2, h, u1, u2 respectively.
for (benchmark = 1:3) {
    integer case_id = 1;
    integer component_count = 3;
    real comparison_tau = standing_paper_tau;
    real rho = 0.0;
    real crossing_tau = 0.0;
    real wave_end_tau = standing_period;
    if (benchmark == 2) {
        comparison_tau = standing_period;
    }
    if (benchmark == 3) {
        case_id = 2;
        component_count = 5;
        comparison_tau = kerr_final_tau;
        rho = nonlinear_rho;
        crossing_tau = kerr_crossing_tau;
        wave_end_tau = kerr_final_tau;
    }
    matrix previous_norms = zeros(component_count, 2);
    for (level = 1:numel(grid_sizes)) {
        integer N = numel(1:grid_sizes(level));
        matrix times = [0.0, comparison_tau];
        % Standing and Kerr runs use the same grid, time integrator and CFL.
        display("Solving case, grid size, comparison tau:", case_id, N, comparison_tau);
        record result = solve_benchmark(N, times, rho, cfl, gauss12_nodes, gauss12_weights);
        assert(result.dimension == 2 && result.fields.D.components == 8 && result.fields.h.components == 1,
            "pdeflux must keep the planar grid and the conserved coefficient layouts");
        assert(numel(result.t) == 2 && result.t(end) == comparison_tau,
            "The native solver must retain the requested comparison time");
        assert(result.max_cfl <= cfl*(1.0 + 64.0*roundoff), "The native solver exceeded the multidimensional CFL limit");
        matrix samples_D = result.fields.D.coefficients;
        matrix samples_h = result.fields.h.coefficients;
        record numerical = sample_components(samples_D, samples_h, 2, N, N, rho);
        record initial_mean = sample_components(samples_D, samples_h, 1, N, N, rho);
        record exact_initial = exact_standing(N, N, 0.0);
        record standing_reference = exact_standing(N, N, comparison_tau);
        matrix exact_d1 = standing_reference.d1;
        matrix exact_d2 = standing_reference.d2;
        matrix exact_h = standing_reference.h;
        matrix initial_d1 = exact_initial.d1;
        matrix initial_d2 = exact_initial.d2;
        matrix initial_h = exact_initial.h;
        real quadrature_delta = 0.0;
        if (case_id == 2) {
            record end_reference = exact_kerr(N, N, comparison_tau, rho, gauss12_nodes, gauss12_weights);
            record start_reference = exact_kerr(N, N, 0.0, rho, gauss12_nodes, gauss12_weights);
            record end_check = exact_kerr(N, N, comparison_tau, rho, gauss8_nodes, gauss8_weights);
            record start_check = exact_kerr(N, N, 0.0, rho, gauss8_nodes, gauss8_weights);
            exact_d1 = end_reference.d1;
            exact_d2 = end_reference.d2;
            exact_h = end_reference.h;
            initial_d1 = start_reference.d1;
            initial_d2 = start_reference.d2;
            initial_h = start_reference.h;
            real end_delta = max(largest_absolute(exact_d1-end_check.d1), largest_absolute(exact_h-end_check.h));
            real start_delta = max(largest_absolute(initial_d1-start_check.d1), largest_absolute(initial_h-start_check.h));
            quadrature_delta = max(start_delta, end_delta);
        }
        real initial_error = max(max(largest_absolute(initial_mean.d1-initial_d1),
            largest_absolute(initial_mean.d2-initial_d2)), largest_absolute(initial_mean.h-initial_h));
        real initial_scale = max(max(largest_absolute(initial_d1), largest_absolute(initial_d2)), largest_absolute(initial_h));
        assert(initial_error <= 128.0*roundoff*max(1.0, initial_scale),
            "The native grid orientation or initial cell averages disagree with the reference");

        matrix displacement_drift = result.fields.D.conservation_drift;
        matrix magnetic_drift = result.fields.h.conservation_drift;
        matrix drift = [abs(displacement_drift(2)), abs(displacement_drift(3)), abs(magnetic_drift(1))];
        real field_peak = max(max(largest_absolute(numerical.d1), largest_absolute(numerical.d2)),
            largest_absolute(numerical.h));
        real leakage = inactive_displacement(samples_D, N);
        real accumulation_allowance = 64.0*roundoff*(N*N + result.steps + 1)*max(1.0, field_peak);
        assert(largest_absolute(drift) <= accumulation_allowance,
            "One of the conserved periodic spatial integrals drifted beyond roundoff allowance");
        assert(leakage <= 128.0*roundoff*max(1.0, field_peak), "The displacement left its Clifford vector plane");
        matrix divergence_error = divergence_norms(numerical.d1, numerical.d2, N, N);

        [matrix exact_u1, matrix exact_u2] = recovery(exact_d1, exact_d2, rho);
        matrix norms = zeros(component_count, 2);
        norms(1, :) = error_norms(numerical.d1, exact_d1);
        norms(2, :) = error_norms(numerical.d2, exact_d2);
        norms(3, :) = error_norms(numerical.h, exact_h);
        if (case_id == 2) {
            norms(4, :) = error_norms(numerical.u1, exact_u1);
            norms(5, :) = error_norms(numerical.u2, exact_u2);
            assert(quadrature_delta <= 0.005*min(norms(1,2), norms(3,2)),
                "Reference quadrature needs more nodes at the requested pre-crossing time");
            kerr_mean_errors(level, :) = transpose(norms(:, 1));
        } else {
            integer first_column = 3*(benchmark-1) + 1;
            standing_mean_errors(level, first_column:(first_column+2)) = transpose(norms(:, 1));
        }
        for (component = 1:component_count) {
            matrix orders = zeros(1, 2);
            if (level > 1) {
                orders = refinement_orders(previous_norms(component, :), norms(component, :));
            }
            real conserved_drift = 0.0;
            if (component <= 3) {
                conserved_drift = drift(component);
            }
            written = written + 1;
            convergence_rows(written, :) = [case_id, rho, N, N, comparison_tau, comparison_tau*L/v0,
                result.steps, result.max_cfl, component, norms(component, :), orders, conserved_drift,
                divergence_error, leakage, quadrature_delta, crossing_tau, wave_end_tau, result.min_dt, result.max_dt];
        }
        previous_norms = norms;
        display("Case, grid size, tau, steps, maximum CFL:", case_id, N, comparison_tau, result.steps, result.max_cfl);
        display("Per-component mean and maximum absolute errors:", norms);
        display("Periodic integral drift, centred divergence mean/max, inactive leakage:", drift, divergence_error, leakage);

        if (benchmark == 1 && N == standing_paper_size) {
            standing_exact_h = exact_h;
            standing_exact_u1 = exact_u1;
            standing_exact_u2 = exact_u2;
            standing_numerical_h = numerical.h;
            standing_numerical_u1 = numerical.u1;
            standing_numerical_u2 = numerical.u2;
            matrix delta_u1 = numerical.u1 - exact_u1;
            matrix delta_u2 = numerical.u2 - exact_u2;
            standing_vector_error = sqrt(delta_u1.*delta_u1 + delta_u2.*delta_u2);
            display("Paper snapshot physical time (s), maximum normalized electric-vector error:",
                comparison_tau*L/v0, largest_absolute(standing_vector_error));
        }
    }
}

% Orders on the first grid are undefined and recorded as zero. Drift of the
% recovered E components is not a conservation diagnostic; its entry is zero.
string csv_header = "case_id,rho,nx,ny,tau,time_s,steps,max_cfl,component_id,mean_absolute_error,maximum_absolute_error,mean_order,maximum_order,conservation_drift,divergence_mean_absolute,divergence_maximum_absolute,inactive_coefficient_maximum,quadrature_delta,kerr_crossing_tau,wave_end_tau,min_dtau,max_dtau";
writematrix(convergence_rows, "wave-convergence.csv", options(header=csv_header));

% --- Publication figures and MP4 exports ---
% The plotted arrays are cell means, with y along rows and x along columns.
% Spatial labels use physical coordinates s1=L*x and s2=L*y.
function void wave2d_axes(real side_length) {
    axis([0.0, side_length, 0.0, side_length]);
    axis("equal");
    xlabel("$s_1\\, (\\mathrm{m})$");
    ylabel("$s_2\\, (\\mathrm{m})$");
}

function void wave2d_arrows(matrix positions, matrix electric_x, matrix electric_y,
                            integer first_arrow, integer stride, real length_per_unit) {
    % Center each arrow on its cell. Length is proportional to |E|, with the
    % same length per unit in the reference, numerical and movie views.
    matrix selected = first_arrow:stride:numel(positions);
    matrix centres = positions(selected);
    matrix sampled_x = electric_x(selected,selected);
    matrix sampled_y = electric_y(selected,selected);
    integer count = numel(centres);
    hold("on");
    for (row = 1:count) {
        for (column = 1:count) {
            real x = centres(column);
            real y = centres(row);
            real vx = length_per_unit*sampled_x(row,column);
            real vy = length_per_unit*sampled_y(row,column);
            if (vx*vx + vy*vy > 1e-16*length_per_unit*length_per_unit) {
                real tip_x = x + 0.5*vx;
                real tip_y = y + 0.5*vy;
                plot([x-0.5*vx, tip_x, tip_x-0.26*vx-0.14*vy,
                      tip_x, tip_x-0.26*vx+0.14*vy],
                     [y-0.5*vy, tip_y, tip_y-0.26*vy+0.14*vx,
                      tip_y, tip_y-0.26*vy-0.14*vx]);
            }
        }
    }
    hold("off");
}

function void wave2d_standing_plate(matrix positions, matrix exact_h,
                                   matrix exact_u1, matrix exact_u2,
                                   matrix computed_h, matrix computed_u1, matrix computed_u2,
                                   matrix electric_error, real side_length) {
    real arrow_scale = 0.105*side_length;
    figure(54, "Name", "2D Clifford standing wave", "NumberTitle", "off");
    clf;
    subplot(2, 2, 1);
    imagesc(positions, positions, exact_h);
    loadplottemplate("styles/standing-h.json");
    wave2d_axes(side_length);
    wave2d_arrows(positions, exact_u1, exact_u2, 9, 18, arrow_scale);
    title("(a) Exact field");
    caption("$h$ in colour, $(u_1,u_2)$ as arrows");

    subplot(2, 2, 2);
    imagesc(positions, positions, computed_h);
    loadplottemplate("styles/standing-h.json");
    wave2d_axes(side_length);
    wave2d_arrows(positions, computed_u1, computed_u2, 9, 18, arrow_scale);
    title("(b) Studio field");
    caption("$h$ in colour, $(u_1,u_2)$ as arrows");

    subplot(2, 2, 3);
    matrix scaled_error = 1e4*electric_error;
    real error_upper = largest_absolute(scaled_error);
    if (error_upper == 0.0) {
        error_upper = 1.0;
    }
    % A sequential palette distinguishes the nonnegative error from signed h.
    imagesc(positions, positions, scaled_error);
    plotstyle(options(font_family="serif", font_size=11, legend_visible=false,
        context_visible=false, grid_visible=false, color_limits=[0.0,error_upper],
        color_map=[0.94,0.96,0.98; 0.72,0.83,0.92; 0.40,0.62,0.80;
                   0.17,0.40,0.65; 0.05,0.19,0.38]));
    wave2d_axes(side_length);
    title("(c) Electric-vector error");
    caption("$10^4\\sqrt{(u_1-u_{1,\\mathrm{ref}})^2+(u_2-u_{2,\\mathrm{ref}})^2}$");
    % A second view of the numerical magnetic field from panel (b).
    subplot(2, 2, 4);
    surf(positions, positions, computed_h);
    loadplottemplate("styles/standing-h.json");
    plotstyle(options(font_family="serif", font_size=11, legend_visible=false,
        context_visible=false, grid_visible=true));
    axis([0.0, side_length, 0.0, side_length, -1.0, 1.0]);
    xlabel("$s_1\\, (\\mathrm{m})$");
    ylabel("$s_2\\, (\\mathrm{m})$");
    zlabel("$h$");
    figcamera(54, 4, options(azimuth=-40.0, elevation=29.0));
    title("(d) Studio surface");
    caption("$h$ as height and colour");

    exportgraphics("figures/2D-clifford-wave-standing-paper.png",
        options(width_cm=19.5, height_cm=17.5, dpi=240, layout="compact",
            overwrite=1, create_directory=1));
}

function void wave2d_convergence_panel(matrix grids, matrix mean_errors,
                                       string label1, string label2) {
    matrix horizontal = log(grids)/log(2.0);
    plot(horizontal, log10(mean_errors(:,1)));
    hold("on");
    plot(horizontal, log10(mean_errors(:,2)));
    hold("off");
    plotstyle(options(font_family="serif", font_size=11, line_width=2.0,
        colors=[0.12,0.36,0.62; 0.72,0.28,0.12],
        context_visible=false, title_near_axes=true));
    legend(label1, label2, options(location="northeast",
        columns=1, font_size=10, box=1));
    xlabel("$\\log_2 N$");
    ylabel("$\\log_{10}$ mean absolute error");
    xlim([4.8,7.2]);
    grid("on");
}

function void wave2d_convergence_plot(matrix grids, matrix standing, matrix kerr) {
    figure(55, "Name", "2D Clifford wave convergence", "NumberTitle", "off");
    clf;
    % Square-grid symmetry makes the transverse components coincide. Combine
    % them in a single curve only when the measured errors agree at each grid.
    matrix difference = max(abs(standing(:,1)-standing(:,2)));
    assert(difference(1) < 1e-10);
    difference = max(abs(standing(:,4)-standing(:,5)));
    assert(difference(1) < 1e-10);
    difference = max(abs(kerr(:,1)-kerr(:,2)));
    assert(difference(1) < 1e-10);
    difference = max(abs(kerr(:,4)-kerr(:,5)));
    assert(difference(1) < 1e-10);
    subplot(2, 2, 1);
    wave2d_convergence_panel(grids, standing(:,[1,3]), "$d_1,\\,d_2$", "$h$");
    title("(a) Standing wave at $T/8$");
    subplot(2, 2, 2);
    wave2d_convergence_panel(grids, standing(:,[4,6]), "$d_1,\\,d_2$", "$h$");
    title("(b) Standing wave at $T$");
    subplot(2, 2, 3);
    wave2d_convergence_panel(grids, kerr(:,[1,3]), "$d_1,\\,d_2$", "$h$");
    title("(c) Diagonal Kerr wave at end time");
    subplot(2, 2, 4);
    wave2d_convergence_panel(grids, kerr(:,[4,3]), "$u_1,\\,u_2$", "$h$");
    title("(d) Recovered electric field");
    exportgraphics("figures/2D-clifford-wave-convergence.png",
        options(width_cm=23.0, height_cm=16.0, dpi=220, layout="compact",
            overwrite=1, create_directory=1));
}

% Interpolate only the display height of a horizontal electric arrow.
% The electric vectors themselves retain the computed cell-centre values.
function real wave2d_movie_height(matrix magnetic, matrix positions, real s1, real s2) {
    real step = positions(2)-positions(1);
    real x_index = (s1-positions(1))/step;
    real y_index = (s2-positions(1))/step;
    integer column = numel(0:floor(x_index));
    integer row = numel(0:floor(y_index));
    real fx = x_index-floor(x_index);
    real fy = y_index-floor(y_index);
    return (1.0-fy)*((1.0-fx)*magnetic(row,column) + fx*magnetic(row,column+1))
         + fy*((1.0-fx)*magnetic(row+1,column) + fx*magnetic(row+1,column+1));
}

function void wave2d_movie_arrows(matrix positions, matrix magnetic,
                                  matrix electric_x, matrix electric_y,
                                  real length_per_unit, real clearance) {
    matrix cells = 5:8:(numel(positions)-3);
    integer count = numel(cells);
    hold("on");
    for (p = 1:count) {
        for (q = 1:count) {
            integer row = numel(1:cells(p));
            integer column = numel(1:cells(q));
            real s1 = positions(column);
            real s2 = positions(row);
            real ux = length_per_unit*electric_x(row,column);
            real uy = length_per_unit*electric_y(row,column);
            if (ux*ux + uy*uy > 1.0e-12*length_per_unit*length_per_unit) {
                real head_x = s1+0.5*ux;
                real head_y = s2+0.5*uy;
                matrix path_x = [s1-0.5*ux, head_x, head_x-0.27*ux-0.18*uy,
                    head_x, head_x-0.27*ux+0.18*uy];
                matrix path_y = [s2-0.5*uy, head_y, head_y-0.27*uy+0.18*ux,
                    head_y, head_y-0.27*uy-0.18*ux];
                real anchor = magnetic(row,column);
                for (knot = 1:numel(path_x)) {
                    anchor = max(anchor, wave2d_movie_height(magnetic, positions, path_x(knot), path_y(knot)));
                }
                matrix height = (anchor+clearance)*ones(1,numel(path_x));
                plot3(path_x, path_y, height);
            }
        }
    }
    hold("off");
}

function void wave2d_movie(matrix times, matrix displacement, matrix magnetic,
                           integer grid_size, real rho, real side_length,
                           real speed, integer figure_number,
                           string style_path, string movie_path) {
    integer frame_count = numel(times);
    real playback_seconds = 10.0;
    real fps = frame_count/playback_seconds;
    matrix positions = side_length*cell_centres(grid_size);
    real arrow_scale = 0.078*side_length;
    real field_limit = largest_absolute(magnetic);
    real height_limit = max(1.0, 1.16*field_limit);
    real arrow_clearance = 0.055*height_limit;
    if (rho == 0.0) {
        figure(figure_number, "Name", "Standing wave over one period", "NumberTitle", "off");
    } else {
        figure(figure_number, "Name", "Diagonal Kerr wave before crossing", "NumberTitle", "off");
    }
    clf;
    record recording = moviecreate(figure_number, options(fps=fps, max_frames=frame_count));
    for (frame = 1:frame_count) {
        record fields = sample_components(displacement, magnetic, frame, grid_size, grid_size, rho);
        surf(positions, positions, fields.h);
        if (frame == 1) {
            loadplottemplate(style_path);
            plotstyle(options(font_family="serif", font_size=12, line_width=1.8,
                legend_visible=false, context_visible=false, grid_visible=true));
            axis([0.0, side_length, 0.0, side_length, -height_limit, height_limit]);
            xlabel("$s_1\\, (\\mathrm{m})$");
            ylabel("$s_2\\, (\\mathrm{m})$");
            zlabel("$h$");
            figcamera(figure_number, 1, options(azimuth=-40.0, elevation=29.0));
        }
        wave2d_movie_arrows(positions, fields.h, fields.u1, fields.u2, arrow_scale, arrow_clearance);
        real seconds = times(frame)*side_length/speed;
        integer rounded_picoseconds = numel(0:floor(1e12*seconds+0.5))-1;
        real displayed_nanoseconds = rounded_picoseconds/1000.0;
        if (rho == 0.0) {
            title("Standing wave   $\\quad t={}\\times10^{-9}\\,\\mathrm{s}$", "Value", displayed_nanoseconds);
        } else {
            title("Diagonal Kerr wave   $\\quad t={}\\times10^{-9}\\,\\mathrm{s}$", "Value", displayed_nanoseconds);
        }
        caption("$\\rho={}$ · Height and colour show $h$ · Arrows show $(u_1,u_2)$", "Value", rho);
        moviecapture(recording);
    }
    record captured = movieinfo(recording);
    assert(captured.frames == frame_count);
    record written = movieexport(recording, movie_path,
        options(format="mp4", width=960, height=800, fps=fps, overwrite=1,
            create_directory=1, max_seconds=180));
    assert(written.frames == frame_count);
    assert(abs(written.duration_seconds-playback_seconds) < 1e-9);
    display("Exported MP4", written.path, written.frames, written.duration_seconds);
    movieclose(recording);
}

matrix paper_max_error = max(standing_vector_error(:));
display("Maximum electric-vector error at T/8", paper_max_error(1));
wave2d_standing_plate(L*standing_paper_centres, standing_exact_h,
    standing_exact_u1, standing_exact_u2, standing_numerical_h,
    standing_numerical_u1, standing_numerical_u2, standing_vector_error, L);
wave2d_convergence_plot(grid_sizes, standing_mean_errors, kerr_mean_errors);

% A 40-by-40 animation grid keeps all 60 stored samples and their complete
% Clifford layouts within the checked field limits. Playback is ten seconds.
record movie_capabilities = uicapabilities();
assert(movie_capabilities.mp4, "An H.264 MP4 encoder is required for the two requested movies.");
integer movie_size = 40;
integer movie_samples = 60;
matrix standing_movie_times = linspace(0.0, standing_period, movie_samples);
matrix kerr_movie_times = linspace(0.0, kerr_final_tau, movie_samples);
record standing_movie = solve_standing(movie_size, movie_size, standing_movie_times, cfl);
wave2d_movie(standing_movie.t, standing_movie.fields.D.coefficients, standing_movie.fields.h.coefficients,
    movie_size, 0.0, L, v0, 56,
    "styles/standing-h.json", "movies/2D-clifford-wave-standing.mp4");
record kerr_movie = solve_kerr(movie_size, movie_size, kerr_movie_times,
    nonlinear_rho, cfl, gauss8_nodes, gauss8_weights);
wave2d_movie(kerr_movie.t, kerr_movie.fields.D.coefficients, kerr_movie.fields.h.coefficients,
    movie_size, nonlinear_rho, L, v0, 57,
    "styles/diagonal-h.json", "movies/2D-clifford-wave-kerr-diagonal.mp4");
