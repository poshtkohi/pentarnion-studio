# Global trajectory identifiability and constrained inputs

`sympoly("trajectory_identifiability",[F;H],X,options(...))` compares two copies of an exact real rational ODE and its observations. The state column is X, F holds the time derivatives, and H holds one to four observations. Supply unknown constants with `parameters=P` and supply fresh declared symbols in `replica=R`, ordered first by X, then by P.

Known inputs can satisfy an explicit ODE. Use `inputs=U,input_law=G`, with one derivative in G for each input. The input law may depend on U and an optional `time=t` clock, whose derivative is one. Both copies have the same input and clock. By default the report quantifies over every common admissible input initial value, with the clock at zero. Set `input_initial=U0` to study a specified experiment and `time_initial=t0` to change the clock origin. `input_constraints=C` adds polynomial equalities (C=0) among the input coordinates and clock. The operation checks that the input law preserves these equalities using exact polynomial-ideal membership after clearing its denominators. A failed invariance check rejects the analysis. Source denominators and canceled poles are retained.

State initial values vary independently between the two copies. `initial_equalities=S` and `initial_nonzero=N` apply the same polynomial restrictions to each initial point. They can fix a state with `initial_equalities=x-x0` or restrict parameters and states to a given locus. These conditions are applied at the initial point. Invariant equalities are available specifically for the known input law.

The solver derives polynomials for equality of the two output streams. It takes successive Lie derivatives along the model pair, using one common nonzero polynomial multiplier to clear denominators while preserving the shared time variable. Once the exact ideal stops growing, it has verified the differential closure used to characterize equality of analytic trajectory germs. `closure=1` records this test. `max_order` sets the highest derivative checked, from 0 to 8. The default is 8. A finite-order result can prove uniqueness but can only report necessary conditions for a coincident trajectory.

For each parameter, the operation tests whether equal-output points with distinct values of that parameter are excluded by exact algebra. `globally_identifiable` means every admissible pair with the same trajectory agrees on that parameter, including pairs far apart and on singular strata included in the domain. A complex-algebraic inconsistency test using the nonzero restrictions suffices for this real implication. The outcome can remain unresolved when real inequalities alone distinguish branches. Strict source sign conditions are relaxed to nonzero restrictions for the proof and enforced when checking real witnesses. Check `domain_status` for whether real nonemptiness was verified. `value` is a column of exact elimination-ideal generators for parameter coincidences. Its real zero set can contain pairs outside the actual projection.

Use `witness=symexact([...;...])` for an exact rational pair ordered as X, P, U, and the clock when present. The two rows must agree on the input and clock. A witness passes only if both rows satisfy the initial conditions and guards and their trajectory equality is certified at all orders. Differences in certified witnesses produce `global_counterexample` parameter verdicts. A failed or absent witness can leave a global ambiguity unresolved.

## Real signs and automatically discovered witnesses

Set `initial_positive=P` to require every entry of the exact polynomial
column P to be strictly positive at both initial points. Studio reduces
these inequalities modulo the coincidence ideal and the ideal for unequal
parameters. The exact sign solver can certify impossibility in its
supported affine, separable, and low-dimensional polynomial classes.
The resulting algebraic projection column can still include points
excluded by the strict inequalities.

Use `witness_search=N` to test up to N candidate pairs, with a maximum of
4096. An optional `witness_grid=G` replaces the default seven rational
values. Fixed shared inputs and the clock are used directly. Every
reported ambiguity includes an exact rational pair. Studio checks all
initial restrictions and requires verified differential closure before
claiming matching analytic output trajectories. Exhausting the finite
grid leaves unresolved cases open.

Set `real_projection=1` to check more cases where a polynomial relation
between the two copies of a parameter is essential. Studio retains exact
consequences of the unequal-parameter saturation in those two coordinates.
It checks the real feasibility of those consequences, the available
strict signs, and the parameter inequality. An empty projection proves
global uniqueness for that parameter. A nonempty or unresolved projection
provides no ambiguity certificate.

[Sign restrictions and hidden inputs](../examples/inference-and-experiment-design/trajectory-signs-and-hidden-inputs)
[Nonlinear parameter projections](../examples/geometry-and-physical-models/real-projections-and-poisson-blocks)

## Eliminate the state under a known input law

`sympoly("constrained_output_eliminate",[F;H],X,options(inputs=U,input_law=G,jets=Y,...))` computes ordinary time derivatives of H along F and G and eliminates X exactly. Give one row in Y per observation, with consecutive jet symbols starting at order zero and ending at order three at most. The result retains parameters, known input coordinates, the clock, and the output jets. Without fixed initial values it applies at all admissible input and clock values. With `input_initial` or `time_initial`, it gives relations at the specified initial snapshot. Algebraic projection relations are returned in `value`, with `derivative_order` and `input_convention` describing the result.

Both operations are in the optional native symbolic module. The exact rational polynomial kernel currently permits eight variables, including copies, output jets and any inverse variable needed for exclusion of poles. Gröbner and jet growth are bounded. [Regular implicit known input laws](implicit-known-input-laws.md) use verified rational derivative graphs and retain their regularity exclusions. The implicit-law solver can recover hidden constraints within its prolongation budget. Free or control-dependent inputs, semialgebraic feasibility beyond the supported sign classes, and exhaustive counterexample search remain open.

[Script and worksheet examples](../examples/inference-and-experiment-design/trajectory-identifiability)

