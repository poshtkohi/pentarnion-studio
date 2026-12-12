# Differential-Algebraic Equations

Explore systems where differential equations and algebraic constraints must hold together. The projects cover consistent initial values, singular mass operators, symbolic constraint analysis and resets at events.

## Start here

| Example | What to try |
| --- | --- |
| [An index-one constraint](implicit-daes-and-hybrid-events/) | Run `index_one_constraint.p` to correct inconsistent starting values, solve the constrained system and compare the differential coordinate with its exact solution. |
| [State-dependent and singular mass](state-dependent-mass/) | Compare a variable-mass decay problem with a two-coordinate system where a singular mass operator imposes an algebraic constraint. |
| [Hidden constraints and free rates](hidden-constraints-and-free-rates/) | Derive constraints implied by the original equations, identify a free rate and verify a local trajectory through admissible initial data. |
| [Exact polynomial decomposition](exact-dae-decomposition/) | Separate the first-derivative equations into algebraic branches and restrict the decomposition to a declared domain. |
| [Higher-index descriptor systems](higher-index-descriptor-systems/) | Study hidden derivatives and consistent initial sensitivities in the supplied index-two and index-three examples. |
| [Hybrid event sensitivities](hybrid-event-sensitivities/) | Follow a falling body through an impact and compare sensitivities at the moving event time with those at a fixed time. |

Open the example's `project.pprj` and choose **Run File** on the script. The index-one example uses the native IDAS solver. Its README explains the optional module and the setup it needs.

[All example categories](../README.md)
