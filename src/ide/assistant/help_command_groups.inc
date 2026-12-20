    {"Machine Learning",
     "mltensor|mladd|mlbuild|mlsub|mlvaluegrad|mlfit|mlsave|mlalgmul|mltreeplan"},
    {"Exact Evidence and Proof Checking", "identity_fixture|lean_info"},
    {"Parallel Computing",
     "parfor|parmap|parfilter|parmap_async|parlimits|parcheckpoint|taskgroup|await_all|background|mutex|"
     "condition|channel|atomic|event|team|threads"},
    {"Interactive Controls and Animation",
     "uicapabilities|uipanel|uislider|uicheckbox|uidropdown|uibutton|uion|uishow|uirun|uiclose|"
     "moviecreate|moviecapture|movieinfo|movieplay|moviepause|movieseek|figcamera|movieexport|movieclose"},
    {"Core Programming",
     "module_info|help|run|input|display|displayprogress|clc|who|tic|if|for|function|compile_info|native|import|options|"
     "indexing|assert|boolean|ctrl+c|outputfcn"},
    {"Data Structures",
     "sequence|seq_get|seq_size|seq_push|seq_push_front|seq_pop|seq_pop_back|seq_set|seq_peek|bytes_from_hex|bytes_hex|"
     "keyed|keyed_put|keyed_add|keyed_get|keyed_values|keyed_contains|keyed_count|keyed_keys|keyed_range|keyed_remove|set_combine|"
     "struct_schema|struct_new|struct_set|variant_schema|variant_new|variant_tag|variant_get|"
     "enum_schema|enum_value|enum_label|option_some|option_none|option_has|option_get|"
     "result_ok|result_error|result_is_ok|result_get|result_get_error|"
     "bitset_new|bitset_get|bitset_set|bitset_count|bitset_combine|"
     "table_column|table_create|table_get|table_set|table_rows|"
     "tree_create|tree_add|tree_children|tree_parent|tree_subtree|tree_set_parent|tree_value|tree_set_value|"
     "trie_create|trie_insert|trie_remove|trie_contains|trie_prefix|trie_key|"
     "interval_index|interval_query|interval_insert|interval_remove|"
     "spatial_index|spatial_query|spatial_nearest|spatial_box|spatial_insert|spatial_remove|"
     "disjoint_set|disjoint_find|disjoint_union|disjoint_connected|disjoint_groups"},
    {"Data and Workspaces",
     "savearchive|export|save|readmatrix|exportexperiment|provenance|saveexperiment"},
    {"Algebras and Polynomial Classification",
     "use_algebra|algebras|algebra_info|algebra_check_gamma1|algebra_leftop|pentarnion|i|pent|realpart|coeff|"
     "gaussian_rational|cubic_root_partition|quadratic_root_partition|regular_chains|ideal_decompose|"
     "principal_primary|primary_univariate|zero_dimensional_radical|shape_primary_decomposition|"
     "shape_position|multilinear_words|polynomial_multiplication_family|associative_deformation|"
     "subspace_closure|coordinate_spaces|product_tensor|solve_left|symoperator|modular_eliminate|"
     "modular_primary_decompose|modular_groebner|modular_matrix|algebraic_field|field_ideal|"
     "algebraic_system_cases|algebraic_embed|algebraic_compositum|algebraic_invariants|"
     "rational_system_cases|polynomial_factorization|rational_field|rational_canonical|smith_form|"
     "hermite_form|basis_dimensions|ideal_syzygies|quadratic_basis_change|algebraic_basis_change|"
     "search_isomorphism|verify_isomorphism"},
    {"Arrays, Linear Algebra and Precision",
     "tensor|ndmatmul|nativearrays|zeros|rand|reshape|find|sum|dot|tensor_weighted_reduce|"
     "tensor_quantile|tensor_moment|tensor_symmetry|tensor_covariance|tensor_reduce|tensor_contract|"
     "matmul|sylvester|det|linsolve|leftop|sparse|vpa|mpsvd|mplstsq|mpqr|mpmatrixfun|mpexpm|mpeigsym|"
     "mpsparsecg|mpsparsegmres|mplu|mplinsolve|ratapprox|symexactmatrix|exactbinary|evalf|"
     "complex_enclosure|complex_spectrum|complex_matrix_function|ndarray|ndadd"},
    {"Calculus and Optimization",
     "jacobianpattern|petscsolve|sin|sinh|exp|strict_convex_qp|certify_improper_integral|"
     "certify_exponential_integral|certify_weighted_improper_integral|certify_integral|jacobian|root|"
     "minimize|trapz|symfeasible|sympredicate|certify_root|certify_range|thirdderivative"},
    {"Interpolation and Approximation", "interp1|interp2|interp3|interpnd|scatteredinterp"},
    {"Signal Processing",
     "fft|ifft|fft2|ifft2|fftn|ifftn|pwelch|spectrogram|istft|cpsd|mscohere|autocorr|findpeaks|peakprops|"
     "fir1|butter|cheby1|cheby2|ellip|iirnotch|iirpeak|filter|filterstate|filtfilt|freqz|impz|resample|decimate|dwt|idwt|wavedec|waverec"},
    {"Geometry and Meshing", cadCommands},
    {"Multiphysics Modelling", multiphysicsCommands},
    {"Differential Equations",
     "deval|daestructure|ito_transform|fdesolve|fdemodel|sdesolve_ito_system|sdesolve_ito_refine|"
     "sdesolve_geometric|sde_passage|sdesolve_linear|ddesolve|ddesolve_variable|ddesolve_state|"
     "certify_retarded_delay|certify_neutral_delay|certified_history_delay_events|"
     "certified_polynomial_delay_events|certified_delay_events|ddesolve_neutral_native|ddesolve_neutral|"
     "ddesolve_linear|daeanalyze|bvpsolve|odeadjoint|masssolve|ode|odeevents|mpcomplexodesolve|"
     "mpbvpsolve|mpfdesolve|mpodesolve|dae_analytic_lift|dae_decompose|daesolve|hybridsolve"},
    {"Special Functions",
     "gamma|rgamma|loggamma|digamma|zeta|hurwitzzeta|erf|erfc|erfi|erfcx|sinpi|cospi|sincpi|"
     "fresnels|fresnelc|airyai|airybi|besselj|bessely|besseli|besselk|"
     "hypergeometric0f1|hypergeometric1f1|hypergeometric2f1|tricomi|dilog|"
     "beta|gammainc|gammaincc|betainc|ellipk|ellipe|ellipf|ellipeinc|"
     "jacobisn|jacobicn|jacobidn|legendre|chebyshevt|chebyshevu|hermite|laguerre|"
     "special_function_enclosure|hypergeometric_series|gauss_series"},
    {"Symbolic Computing",
     "cas|syms|symode|symform interior|ode_taylor|fuchsian_matrix_monodromy|trajectory_identifiability|"
     "constrained_output_eliminate|input_residuals|differential_identifiability|"
     "differential_characteristic_decompose|differential_decompose|differential_jet_fiber|"
     "differential_eliminate|observable_ode|irregular_riccati_connection|coupled_stokes_connection|"
     "irregular_auto_connection|irregular_polynomial_connection|irregular_stokes_connection|"
     "fuchsian_singular_connection|fuchsian_matrix_transport|"
     "reconstruct_recurrence|match_rational_ansatz|fuchsian_monodromy|operator_adjoint|"
     "operator_transform|operator_closure|ramified_series|discover_rational_integrals|"
     "search_time_symmetries|operator_factor|exterior_power|fuchsian_rank_one|fuchsian_exterior|"
     "fuchsian_algebraic_rank_one|fuchsian_algebraic_exterior|operator_compose|"
     "symadvanced|sympoly|integrating_factors|symoriginal|symrule|sym|symexpand"},
    {"Dynamics and Certificates",
     "exclude_periodic_orbits|discover_polynomial_connections|certify_generalized_hopf|"
     "certify_double_hopf|certify_directional_escape|verify_rational_connection|"
     "certify_affine_connection|certify_planar_hopf|basins|certify_linear_flow|search_diagonal_lyapunov|"
     "linear_state_space|verify_affine_sdp|verify_continuous_riccati|restrict_affine_flow|"
     "verify_lie_symmetry|exclude_periodic_lyapunov|verify_regional_lyapunov|certify_periodic_curve|"
     "classify_affine_linear_orbits|classify_radial_orbits|scan_spatial_orbits|search_spatial_orbits|"
     "discover_spatial_orbit|discover_periodic_orbit|certify_periodic_orbit|certify_trapping_region|"
     "certify_nonlinear_flow|search_dynamics_sos|search_affine_sdp|mapiterate|lyapunov|"
     "common_linear_lyapunov|linear_lyapunov|quartic_sos|affine_sdp_line|poisson_synthesize|"
     "poisson_structure|periodicorbit|refinebifurcation"},
    {"Statistics and Inference",
     "distpdf|distcdf|distinv|distrand|bootstrap|covariance|quantile|histogram|normpdf|"
     "bayes_trajectory_design|odemultistartfit|bayes_hmc|bayes_hierarchical_hmc|"
     "bayes_slice|bayes_metropolis|bayes_gaussian_schedule|shapley_gaussian_quadratic|shapley_gaussian|"
     "bayes_gaussian_hierarchical|bayes_linear_gaussian|bayes_adaptive_design|bayes_design|"
     "bayes_discrete|predictionbands|lsqfit|variance|shapley_finite|shapley_gaussian_polynomial|"
     "shapley_student_t|shapley_polynomial_density|sensitivity|profilefit|modelsensitivity"},
    {"Geometry and Mechanics",
     "tetrahedralize_volume|metric_geometry|geodesic_field|meshclosest|intrinsicgeometry|"
     "dimension_scales_shared|quantity|mechanicsdae|unitcheck|reduce_dimensionless_search|"
     "certify_rational_dimension_scales|dimension_scales|nondimensional_ode|variational_jets|"
     "curve_geometry|surface_geometry|symcoords|chartgeometry|mechanics|meshplane|dform|"
     "constrainedmechanics"},
    {"PDE, Finite Elements and Model Reduction",
     "pdeflux|pdeimplicit|femsystem|pde_discretize|galerkin_reduce|balanced_truncation|pod|pdesolve|pdesolve2|"
     "pdeensemble|surfaceheat|robin|femsolve3_darcy|femsolve3_certified|femsolve3|femsolve"},
    {"Graphics and Figures",
     "saveplottemplate|bar|figure|subplot|title|surf|mesh|grid|hold|animatefield"},
    {"Research Workflows and Networks",
     "evolve|ensemble|analysisrecord|refinerows|searchrows|searchset|discover|graph|graphsparse|"
     "networksolve|verifyexperiment|newcandidaterun"},
