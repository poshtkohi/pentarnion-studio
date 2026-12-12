# Automatic regional search for spatial periodic orbits

Use `sympoly("scan_spatial_orbits",F,X,options(lower=L,upper=U,period=T))`
with two to six independent real states and a guarded exact rational
autonomous field. Supply exact rational state bounds in state order and
a two-entry positive period window. The result concerns nonconstant
periodic trajectories entirely contained in this closed region with
a return period in that window. A trajectory's least period is
reported separately when certified.

Studio subdivides the region and builds its own coordinate sections.
Each cut plane is searched over the full cross-section of the region.
A periodic trajectory that avoids every cut stays in a single leaf.
A leaf can exclude such a trajectory when one state component is
strictly monotone, or the symmetric Jacobian has a verified positive
or negative definite sign throughout the leaf. The latter excludes
periodicity by comparing phase shifts of the same trajectory. A
Frobenius bound for the Jacobian and Wirtinger's inequality also
exclude any nonconstant trajectory whose positive return period is
too short. The check uses the rational lower bound (6<2pi).

To propose the bounded domain automatically, pass `options(seed=S,horizon=H)`
instead of `lower`, `upper` and `period`. The bounded RK4 pilot follows the
seed until a same-direction coordinate-section return. The candidate state
region and period window are converted to exact dyadic bounds and the
crossing initializes a numerical refinement. The normal interval section
search independently checks any proposed return. The pilot uses 64–1024 steps
(`pilot_steps`, default 256), and defaults to two numerical probes. The
`automatic_region_proposed` flag only reports a proposed region. Any proof
applies to the resulting exact domain in the proof ledger. Without a
proposed window the result is unresolved and gives no orbit exclusion.

[Automatic planar and spatial window examples](../examples/validated-dynamics/automatic-orbit-windows)

Set `return_linearization=1` to request a [validated local return-map
derivative](validated-return-map-derivatives.md) for certified section returns.

Each generated section uses the [validated affine-section search](../specs/spatial_orbit_search_v0_2.txt).
Set `probe_budget` to 1–8 to also use automatically selected Runge–Kutta
and Newton starting points on wider sections. Studio verifies any proposed
root independently in a narrow exact rational box. The probe phase has no
effect on completeness of the original regional and section domains.
`probe_rk_pieces` is 32–1024. `probe_radius` is an exact rational half-width
for the candidate box. In three or four states the defaults are 384 steps
and 1/25000000. In five or six states the defaults are 96 steps and 1/500000,
which leave more of the work budget for validated integration. The proof
ledger records the settings and the report gives attempted and certified
probe counts.
Potential source poles, equilibria, tangencies, interval wrapping and
resource limits can leave section returns unresolved. A certified
return includes its own period enclosure and can remain valid
independently of incomplete regional coverage.

The region and all generated section domains must be classified for
`coverage_complete=1`. A certified root of the section problem
may leave the region. Continuous interval tubes through a full
return test containment, and `orbit_excluded=1` requires complete
coverage with every detected return proved outside. A root or box
with unproved containment preserves that uncertainty in the result.

`root_count` counts certified section returns. The same orbit may
contribute multiple returns. Two returns are identified only when a
validated continuous crossing of one trajectory enters the other
return's unique seed and period box. The report gives evidence for
verified identical pairs and for distinct pairs certified by disjoint
least periods or disjoint complete trajectory enclosures. Unresolved
identity pairs are counted. Neither overlapping boxes nor numerical
proximity determine identity.

An optional `lyapunov=V` requests exact exclusion for an
unconditional rational polynomial field. The method checks weak
monotonicity on the whole closed region and proves stationarity for
trajectories that stay in the zero-drift set. Use `lyapunov_squares`,
`lyapunov_sign` and `lyapunov_rounds` for the same witness,
direction and prolongation settings as
[exact weak-Lyapunov exclusion](exact-periodic-lyapunov-exclusion.md).
An inconclusive certificate leaves the interval search in use.
If the exact proof succeeds, `lyapunov_exclusion_proved=1` and
`orbit_excluded=1` cover all periods of trajectories wholly inside
the region. With `initial_depth=0` the proven region needs no cuts.
Forced cuts still search for returns of passing trajectories. They
may leave `coverage_complete=0` even when contained cycles have
been excluded exactly. The proof ledger retains the exact certificate
and the regional leaves that use it.

`region_depth` is 0–4 (default 2). `initial_depth` forces early cuts
even through a region that already excludes contained orbits and is
useful for studying orbits passing through it. The defaults for
`section_boxes`, `section_depth` and `max_steps` are 31, 8 and
8192. The overall slab allowance is shared across generated sections,
containment and identity checks. `trace_pieces` defaults to 16 per
shooting segment and accepts 0–128. Complete tracing and pair checks
process at most the first 16 returns. The proof ledger records all
partitions, section leaves and partial results even when these limits
are reached.

An exhaustive result depends on the declared field, region, and period window.
General exact periodic-orbit counting for real polynomial fields is noncomputable
in the computable-analysis model, even for planar fields. The result follows
from [Graça and Zhong, Theorem A](https://arxiv.org/abs/2101.07701).

[Program and worksheet](../examples/validated-dynamics/automatic-regional-spatial-orbits)
[Wide-region discovery example](../examples/validated-dynamics/automatic-wide-spatial-orbit-discovery)
[Six-state orbit discovery and exact regional exclusion](../examples/validated-dynamics/six-state-spatial-orbit-search)

For related validated section methods, see
[Kapela, Wilczak and Zgliczyński](https://ww2.ii.uj.edu.pl/~wilczak/papers/poincare.pdf).
