# Solver-driven polynomial Lyapunov and trapping certificates

Use `sympoly("search_dynamics_sos", F, [x;y])` for an autonomous exact rational polynomial field with equilibrium at zero. The search constructs an unknown polynomial Lyapunov function `V` and solves jointly for its positive semidefinite Gram matrices. A fixed exact rational `margin` ε is positive and defaults to 1/100. The joint identities are `V−ε||x||²=SOS` and `−Lie_F(V)−ε||x||²=SOS`. Exact PSD pivot checks and polynomial substitution establish the inequalities independently of the numerical search.

In global mode `verified_global_asymptotic_stability` proves that all trajectories converge to zero. The lower bound makes Lyapunov sublevels compact and the decay bound is strict away from zero. The reported sublevel barrier is `V−level`, with `level=1` by default.

Supply an exact positive `radius=R` for a local ball certificate. The decay identity then admits a term `(R²−||x||²)*SOS`. Studio requires `0<level<εR²` and defaults to `εR²/2`. The Lyapunov bound proves that the entire chosen sublevel lies inside the ball, where strict decay certifies forward invariance. The returned `verified_trapping_sublevel` applies to that sublevel. Strict decrease excludes every nonstationary periodic orbit in the certified domain. The report records `periodic_exclusion="global"` or `"certified_sublevel"`.

The exact `value` is `V`. The report carries `lie_derivative`, `barrier`, `lyapunov_gram`, `decay_gram`, and when applicable `ball_multiplier_gram`. Each Gram block has a matching `_basis` field. Work limits include one to three states, field degree at most five, and a Lyapunov basis degree of one to three subject to the Gram size budget. Set `iterations` between 1 and 1024. A failed search leaves the stability question open. The operation targets a known equilibrium at zero using global or ball constraints and covers a bounded rational SOS ansatz.

- [Pentarnion script](../examples/validated-dynamics/exact-dynamics-sos-search/find-lyapunov-and-trapping-certificates.p)
- [Studio worksheet](../examples/validated-dynamics/exact-dynamics-sos-search/find-lyapunov-and-trapping-certificates.pw)
