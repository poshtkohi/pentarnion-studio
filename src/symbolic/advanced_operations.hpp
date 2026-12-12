#pragma once

#include <algorithm>
#include <iterator>
#include <optional>
#include <string_view>

namespace penta::symbolic {

enum class AdvancedShape { Scalar, Matrix, Element };

inline bool jacobiName(std::string_view name) {
    return name=="jacobisn"||name=="jacobicn"||name=="jacobidn";
}

inline bool planarMultiplierOperation(std::string_view operation) {
    return operation=="integrating_factors"||operation=="inverse_jacobi_multipliers";
}

inline bool exactMatrixOperation(std::string_view operation) {
    return operation=="exact_matrix"||operation=="quadratic_matrix"||
           operation=="algebraic_matrix"||operation=="rational_matrix";
}

inline constexpr const char* exactMatrixFields[]{"row_basis","column_basis","nullspace","left_nullspace",
    "row_transform","row_transform_inverse","particular","inconsistency_witness"};

inline constexpr const char* quadraticBasisFields[]{"basis_matrix","inverse_basis","unit","conjugation","metric"};

inline bool algebraicTableOperation(std::string_view operation) {
    return operation=="algebraic_table"||operation=="algebraic_basis_change";
}

inline bool isomorphismOperation(std::string_view operation) {
    return operation=="verify_isomorphism"||operation=="search_isomorphism";
}

inline bool generatedStructureSpace(std::string_view operation) {
    return operation=="generated_subalgebra"||operation=="generated_left_ideal"||
        operation=="generated_right_ideal"||operation=="generated_two_sided_ideal";
}

inline constexpr const char* smithFormMatrices[]{"left_transform","right_transform","invariant_factors"};

inline constexpr const char* rationalCanonicalMatrices[]{"similarity","similarity_inverse","invariant_coefficients",
    "invariant_degrees","characteristic_coefficients","minimal_coefficients"};

inline bool algebraTensorOperation(std::string_view operation) {
    return operation=="product_tensor"||operation=="commutator_tensor"||operation=="associator_tensor";
}

inline constexpr const char* algebraTensorCounts[]{"tensor_rank","dimension","contracted"};
inline constexpr const char* algebraTensorLabels[]{"first_pair","last_pair","algebra_id","coefficient_domain","flattening"};

inline bool polynomialFactorOperation(std::string_view operation) {
    return operation=="factor"||operation=="squarefree";
}

inline bool differentialOperatorOperation(std::string_view operation) {
    return operation=="operator_compose"||operation=="operator_apply"||operation=="operator_closure";
}

inline bool differentialJetRingOperation(std::string_view operation) {
    return operation=="differential_normal_form"||operation=="dae_jet_decompose"||
           operation=="discover_invariant_branches";
}
inline constexpr const char* modularMatrixFields[]{"row_transform","row_transform_inverse","nullspace"};

inline constexpr const char* metricGeometryMatrices[]{"inverse_metric","connection","riemann","path_metric",
    "transport_generator","chart_metric","chart_inverse","chart_inverse_jacobian"};
inline constexpr const char* curveGeometryMatrices[]{"acceleration","curvature_vector"};
inline constexpr const char* curveGeometryScalars[]{"speed_squared","curvature_squared"};
inline constexpr const char* surfaceGeometryMatrices[]{"weighted_second_form","tangent","normal","mean_curvature_vector"};
inline constexpr const char* surfaceGeometryScalars[]{"determinant","gaussian_curvature","mean_curvature_squared"};

inline constexpr const char* poissonMatrices[]{"skew_residual","jacobi_residual","hamiltonian_field",
    "field_residual","casimir_residual","casimir_basis"};
inline constexpr const char* poissonStatuses[]{"poisson_status","hamiltonian_status","casimir_status","search_status"};
inline constexpr const char* poissonCounts[]{"dimension","search_degree","casimir_dimension"};

inline bool trajectoryOperation(std::string_view operation) {
    return operation=="trajectory_identifiability"||operation=="constrained_output_eliminate";
}

inline constexpr const char* trajectoryCounts[]{"derivative_order","identified_parameters","ambiguous_parameters",
    "input_count","input_invariants","input_law_equations","input_prolongation_rounds","witness_trials"};
inline constexpr const char* trajectoryDescriptions[]{"outcome","domain_status","parameter_statuses",
    "input_convention","witness_status","localization_guard","scope","input_law_status","input_prolongations"};

inline constexpr const char* differentialIdentifiabilityCounts[]{"generic_rank","unknown_count","state_rank",
    "parameter_rank","derivative_order","identified_parameters","identified_combinations","ambiguous_combinations",
    "input_count","input_jet_columns","has_explicit_clock"};
inline constexpr const char* differentialIdentifiabilityDescriptions[]{"outcome","closure_reason",
    "domain_conditions","regularity_conditions","parameter_statuses","combination_statuses","input_convention"};

inline constexpr const char* dimensionlessGroupCounts[]{"dimension_rank","groups","base_dimensions","quantities"};

inline bool modularIdealProjection(std::string_view operation) {
    return operation=="modular_eliminate"||operation=="modular_saturate";
}

inline bool parametricRootPartition(std::string_view operation) {
    return operation=="quadratic_root_partition"||operation=="cubic_root_partition";
}

inline bool orderedStructureSolve(std::string_view operation) {
    return operation=="solve_left"||operation=="solve_right";
}

inline std::optional<AdvancedShape> advancedShape(std::string_view builtin, std::string_view operation) {
    using namespace std::string_view_literals;
    if(builtin=="symadvanced"&&(operation=="complex_enclosure"||operation=="complex_spectrum"||
        operation=="complex_matrix_function"||operation=="gauss_series"))
        return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&(operation=="reconstruct_recurrence"||operation=="operator_series_recurrence"))
        return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&(operation=="certified_delay_events"||operation=="certified_history_delay_events"||
        operation=="certified_polynomial_delay_events"||operation=="certify_neutral_delay"||operation=="certify_retarded_delay"||
        planarMultiplierOperation(operation)))
        return AdvancedShape::Matrix;
    if(builtin=="symadvanced"&&(operation=="hypergeometric_series"||operation=="multilinear_words"))
        return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&(parametricRootPartition(operation)||operation=="metric_geometry"||operation=="geodesic_field"||operation=="surface_geometry"||operation=="curve_geometry"||operation=="verify_rational_connection"||operation=="primary_univariate"))
        return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&(operation=="operator_compose"||operation=="operator_closure"||operation=="operator_factor"||operation=="operator_transform"||operation=="operator_adjoint"||operation=="variational_jets"))return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&(operation=="match_rational_ansatz"||operation=="certify_affine_connection"||
        operation=="discover_polynomial_connections"||operation=="certify_generalized_hopf"||operation=="certify_double_hopf"||
        operation=="certify_directional_escape"))return AdvancedShape::Matrix;
    if(builtin=="symadvanced"&&(operation=="special_function_enclosure"||operation=="fuchsian_matrix_transport"||
       operation=="irregular_auto_connection"||
       operation=="irregular_polynomial_connection"||
       operation=="fuchsian_singular_connection"||operation=="irregular_stokes_connection"||
       operation=="coupled_stokes_connection"||operation=="irregular_riccati_connection"))
        return AdvancedShape::Matrix;
    if(builtin=="symadvanced"&&operation=="fuchsian_monodromy")return AdvancedShape::Scalar;
    if(builtin=="symadvanced"&&operation=="fuchsian_matrix_monodromy")return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&operation=="ramified_series")return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&operation=="operator_apply")return AdvancedShape::Scalar;
    if(builtin=="sympoly"&&differentialJetRingOperation(operation))return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&(operation=="differential_decompose"||operation=="differential_characteristic_decompose"))
        return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&operation=="dae_analytic_lift")return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&operation=="dae_decompose")return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&operation=="differential_jet_fiber")return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&operation=="zero_dimensional_radical")return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&(operation=="regular_chains"||operation=="field_ideal"))return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&(operation=="discover_rational_integrals"||operation=="restrict_polynomial_flow"))
        return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&(operation=="search_time_symmetries"||operation=="integrability_test"||operation=="reduce_integral_level"))
        return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&operation=="restrict_affine_flow")return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&operation=="verify_lie_symmetry")return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&(operation=="principal_primary"||operation=="ideal_decompose"))
        return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&operation=="shape_primary_decomposition")return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&(operation=="shape_position"||operation=="ideal_syzygies"))return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&operation=="exclude_periodic_lyapunov")return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&(operation=="verify_regional_lyapunov"||operation=="search_diagonal_lyapunov"))
        return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&(operation=="discover_spatial_orbit"||operation=="search_spatial_orbits"||
        operation=="scan_spatial_orbits"))return AdvancedShape::Scalar;
    if(builtin=="sympoly"&&operation=="classify_affine_linear_orbits")return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&(operation=="classify_radial_orbits"||operation=="affine_sdp_line"||operation=="quartic_sos"||operation=="search_affine_sdp"||operation=="search_sos"||operation=="certify_planar_hopf"))return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&operation=="search_dynamics_sos")return AdvancedShape::Scalar;
    if(builtin=="sympoly"&&operation=="discover_periodic_orbit")return AdvancedShape::Scalar;
    if(builtin=="sympoly"&&(operation=="certify_periodic_orbit"||operation=="certify_periodic_curve"))return AdvancedShape::Scalar;
    if(builtin=="sympoly"&&(operation=="certify_nonlinear_flow"||operation=="certify_trapping_region"||operation=="exclude_periodic_orbits"))return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&trajectoryOperation(operation))return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&(operation=="poisson_structure"||operation=="poisson_synthesize"||
                           operation=="differential_identifiability"))
        return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&(operation=="rational_field"||operation=="rational_matrix"||operation=="certify_root"||operation=="certify_integral"||operation=="certify_improper_integral"||operation=="certify_weighted_improper_integral"||operation=="certify_exponential_integral"))
        return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&(operation=="ito_transform"||operation=="observable_ode"||operation=="nondimensional_ode"||operation=="ode_taylor"||operation=="differential_eliminate"))return AdvancedShape::Matrix;
    if(builtin=="symadvanced"&&operation=="reduce_dimensionless_search")return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&(operation=="certify_rational_dimension_scales"||operation=="shapley_polynomial_density"))
        return AdvancedShape::Matrix;
    if(builtin=="symadvanced"&&operation=="shapley_finite")return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&(operation=="shapley_gaussian_polynomial"||operation=="shapley_student_t"))
        return AdvancedShape::Matrix;
    if(builtin=="symadvanced"&&operation=="dimension_scales")return AdvancedShape::Matrix;
    if(builtin=="symadvanced"&&(operation=="dimensionless_groups"||operation=="linear_lyapunov"||operation=="common_linear_lyapunov"||operation=="certify_linear_flow"))
        return AdvancedShape::Matrix;
    if(builtin=="symadvanced"&&operation=="linear_state_space")return AdvancedShape::Matrix;
    if(builtin=="symadvanced"&&operation=="strict_convex_qp")return AdvancedShape::Matrix;
    if(builtin=="symadvanced"&&operation=="verify_affine_sdp")return AdvancedShape::Matrix;
    if(builtin=="symadvanced"&&(operation=="sylvester"||operation=="verify_continuous_riccati"))
        return AdvancedShape::Matrix;
    if(builtin=="symadvanced"&&operation=="modular_matrix")return AdvancedShape::Matrix;
    if(builtin=="symadvanced"&&(operation=="hermite_form"||operation=="smith_form"||operation=="rational_canonical"))
        return AdvancedShape::Matrix;
    const auto contains = [operation](const auto& names) {
        return std::find(std::begin(names),std::end(names),operation)!=std::end(names);
    };
    if(builtin=="symstructure") {
        static constexpr std::string_view names[]={"derivations"sv,"centre"sv,"commutant"sv,"left_nucleus"sv,"middle_nucleus"sv,
            "right_nucleus"sv,"left_annihilator"sv,"right_annihilator"sv,"centralizer"sv,"left_kernel"sv,"right_kernel"sv,
            "idempotent_equations"sv,"square_zero_equations"sv,"singular_left_equation"sv,
            "singular_right_equation"sv,"automorphism_equations"sv,"verify_automorphism"sv,"basis_dimensions"sv,"basis_change"sv,"quadratic_basis_change"sv,"algebraic_basis_change"sv,
            "associative_deformation"sv,"polynomial_multiplication_family"sv};
        return (contains(names)||operation=="coordinate_spaces"||operation=="subspace_closure"||orderedStructureSolve(operation)||
                generatedStructureSpace(operation)||algebraTensorOperation(operation)||
                isomorphismOperation(operation))?
            std::optional(AdvancedShape::Matrix):std::nullopt;
    }
    if((builtin=="sympoly"&&operation=="quadratic_matrix")||(builtin=="symadvanced"&&operation=="exact_matrix"))
        return AdvancedShape::Matrix;
    if(builtin=="sympoly"&&(operation=="algebraic_field"||operation=="algebraic_matrix"||operation=="algebraic_table"||
        operation=="algebraic_embed"||operation=="algebraic_invariants"||operation=="algebraic_compositum"||
        operation=="algebraic_system_cases"||operation=="algebraic_tensor"))
        return AdvancedShape::Matrix;
    if(builtin=="sympoly") {
        if(operation=="modular_groebner"||operation=="modular_primary_decompose"||modularIdealProjection(operation))
            return AdvancedShape::Matrix;
        if(operation=="modular_normal_form")return AdvancedShape::Scalar;
        static constexpr std::string_view collection[]={"info"sv,"groebner"sv,"squarefree"sv,"factor"sv,"saturate"sv,"first_integrals"sv,"verify_invariant_ideal"sv,
            "linear_cases"sv,"quadratic_cases"sv,"diagonal_first_integral_cases"sv,
            "commuting_fields"sv,"darboux_search"sv,"verify_affine_flow"sv,"compactify"sv,"verify_auxiliary_trajectory"sv,"word_dependencies"sv,"linear_system_cases"sv,"rational_system_cases"sv,
            "quadratic_field"sv,"quadratic_linsolve"sv,"quadratic_polydivide"sv,"search_flow_equivalence"sv,"planar_darboux_lines"sv,"compactify_directional"sv,"certify_range"sv};
        static constexpr std::string_view scalar[]={"divide"sv,"gcd"sv,"normalize"sv,"lcm"sv,"reduce"sv,"isolate_real"sv,"resultant"sv,"discriminant"sv,"verify_darboux"sv,"verify_rational_integral"sv,"certify_equilibrium"sv,"mp_refine_root"sv};
        if(contains(collection))return AdvancedShape::Matrix;
        return contains(scalar)?std::optional(AdvancedShape::Scalar):std::nullopt;
    }
    if(builtin!="symadvanced")return {};
    static constexpr std::string_view matrices[]={"matrix_rref"sv,"matrix_nullspace"sv,"matrix_inverse"sv,"matrix_exp"sv,
        "linear_solve"sv,"groebner"sv,"constant_linear_ode"sv,"integrate_components"sv};
    static constexpr std::string_view scalars[]={"ping"sv,"identity"sv,"simplify"sv,"expand"sv,"diff"sv,"integrate"sv,"limit"sv,
        "series"sv,"sum"sv,"product"sv,"laplace"sv,"inverse_laplace"sv,"fourier"sv,"inverse_fourier"sv,
        "mellin"sv,"inverse_mellin"sv,"normalize"sv,"factor"sv,"resultant"sv,"normal_form"sv,
        "matrix_det"sv,"matrix_rank"sv,"flint_determinant"sv,"flint_sqrt_ball"sv,"solve"sv,"linear_cases"sv,"numeric"sv,"function"sv,"recurrence"sv,
        "ode"sv,"solve_ode"sv,"solve_pde"sv,"inequality"sv,"roots"sv,"formal"sv,"apply"sv,"substitute"sv,
        "matrix_characteristic"sv,"matrix_eigen"sv,"matrix_rowspace"sv,"matrix_columnspace"sv,
        "solve_system"sv,"polynomial_system"sv,"fraction"sv,"apart"sv,"eliminate"sv,"saturate"sv,"ideal_membership"sv,
        "discriminant"sv,"polynomial_degree"sv,"polynomial_terms"sv,"polynomial_gcd"sv,"polynomial_lcm"sv,
        "polynomial_division"sv,"square_free"sv,"coefficients"sv,"leading_term"sv};
    if(contains(matrices))return AdvancedShape::Matrix;
    return contains(scalars)?std::optional(AdvancedShape::Scalar):std::nullopt;
}

}

