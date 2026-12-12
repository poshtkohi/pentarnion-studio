# Polynomial differential jets and invariant branches

These operations use the optional native symbolic module. All equations and test expressions are unconditional polynomials over the rationals. A jet matrix has one row per dependent variable. Columns list the state, its first derivative, its second derivative and so on. Declare each entry as a distinct real symbolic variable. The jet entries and optional clock and parameter symbols share the native ring's eight-variable limit. Additional native limits include 16 input equations or queries, 32 distinct prolonged generators and 48 basis generators. Too large a calculation returns a resource-limit report.

## Differential normal forms

```text
syms x u a y v b real;
record r=sympoly("differential_normal_form",y-x^2,[x,u,a;y,v,b],
    options(query=[v-2*x*u;b-2*u^2-2*x*a],ranking="orderly"));
```

The two entries of `r.value` are zero. The total derivative sends each jet to the next jet in its row. An optional `time=t` has derivative one, and `parameters=P` lists constants. The default `orderly` ranking gives higher derivatives priority across all rows. With `ranking="elimination"`, earlier rows have priority over every derivative of later rows. Within each row, higher derivatives still lead. Both rankings use a lexicographic polynomial order.

`r.prolonged_generators` contains the normalized equations and their available total derivatives. `r.basis_certificates` expresses the rows of `r.basis` in these generators. `r.query_certificates` expresses each query minus its remainder in the basis. These are exact statements in the finite jet ideal. New consequences can arise at higher jet orders.

## Polynomial DAEs

```text
syms x u a real;
record r=sympoly("dae_jet_decompose",u^2-x,[x,u,a],
    options(keep_order=0));
```

The first jet equation does not solve linearly for velocity. The routine nevertheless checks the finite jet constraints exactly and separates the cases `u ≠ 0` and `u = 0`. At rank zero the retained coordinate satisfies `x=0`. A rank stratum uses one nonzero minor and the zero minors required to isolate its rank and make the strata disjoint. The Jacobian uses the highest derivative of each state present in the original equations, with the first derivative as the minimum. The operation has a limit of 32 minor tests. `keep_order` selects the highest retained derivative, defaulting to state coordinates alone. Use `time` and `parameters` as in the normal-form operation.

With `persistent_rank=1`, the higher-rank minors are prolonged because they vanish along the entire constant-rank interval. For this example, persistence of `u=0` also imposes `a=0`. The default pointwise mode allows rank changes.

`r.value` lists the global elimination equations and `r.projection_certificates` expresses them in the prolonged input equations. `r.components` records finite jet constraints, guards, and exact projection certificates per stratum. `r.excluded_components` records algebraic contradictions. A nonconstant nonzero guard normally uses one extra indeterminate to saturate the branch. A full eight-symbol ring has no space for this indeterminate. In that case the report gives necessary projected equations, marks their projection kind, and increments `unsaturated_count`. Projected equations describe algebraic closure information. Real lift existence, analytic trajectory existence, and differentiation index require additional analysis.

## Automatic invariant branch discovery

```text
syms x y real;
record r=sympoly("discover_invariant_branches",[1;2*x],[x;y]);
```

The report finds `x^2-y=0` without a supplied constraint. Candidate sources are coordinates, field components, their pairwise sums and differences, and degree-two polynomial first integrals for rings with up to four symbols. The optional FLINT backend contributes exact factors for bounded seeds, and `options(candidates=C)` adds a column of seeds. Use `time` for a nonautonomous field, or `parameters` to list constants. Each invariant hypersurface satisfies an exact identity of the form `D(f)=k f`. The report returns the tested hypersurfaces in `value` and their cofactors in `cofactors`. It separately checks the common equilibrium ideal for autonomous fields. This is a bounded search of candidate invariants.
