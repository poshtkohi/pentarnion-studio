# Coupled differential charts

## Weighted derivative rankings

Use `ranking="weighted_orderly",ranking_weights=[w1;w2;...]` in
`differential_normal_form`. Jet order plus the signed state weight
sets priority. The declared state order breaks ties. Each weight is
an integer from −64 to 64. Thus one state can be eliminated before the
lowest derivatives of another without imposing block elimination on
every order. The exact Gröbner witness certifies the declared finite
jet ring.

## Coupled characteristic decomposition

```p
syms x v y w real;
record branches=sympoly("differential_characteristic_decompose",
    [v^2-x;w-v],[x,v;y,w]);
```

Give one row of consecutive jets per dependent state. The search tests
profiles of highest active derivatives. For each profile, Studio computes
the exact elimination ideal in the retained jets and checks its
membership certificates. A nonzero Jacobian minor defines a rational
ordinary differential chart on that locus. Studio verifies the Cramer
identities, substitutes the generated higher jets into every original and
branch equation, and checks the localized differential prime components.

On a branch where the minor stays zero, its available total derivatives
are retained. The solver recomputes the elimination basis and tests
lower leader profiles as well as the original profile. In the example,
the minor is proportional to `v`. The persistent branch has `x=v=w=0`
and constant `y`. The moving branch has `v'=w'=1/2` on the nonzero
locus. An isolated zero of a chart's minor may still admit an analytic
continuation, as the next example illustrates.

The certificate applies to the declared jet layout and regular rational
charts. When a lower-rank minor gives independent free rates, Studio can
verify a [free-rate chart](rank-deficient-coupled-charts.md). Other
rank-deficient branches can remain partial. The limits are four state
rows, eight declared symbols including an optional clock, six retained
chart variables including the clock, 96 tested minors and the existing
exact work budget. The finite system does not classify real feasibility
of each algebraic component.

## Automatic analytic contact charts

The automatic form of `dae_analytic_lift` searches rational jet
parametrizations for coupled and higher-order systems. Supply exact
`initial_jet` values and, for a time-dependent system, `time` and
optional `time_initial`. The search finds rational graphs over selected
jet coordinates, solves the contact equations for their rates, and
checks every contact identity and source residual. Retained chart
denominators must be nonzero at the anchor. The contact pivot may vanish
at the anchor if its quotient is regular there by exact cancellation.

The coupled example finds `x=v^2`, `y=2v^2` and `v'=1/2` through the
zero-velocity jet. Studio certifies local analytic existence and
uniqueness of the rational chart ODE. Other source branches can share
the same jet. There are at most 48 coordinate sets, four chart
coordinates and the existing polynomial work budget. The contact search can also choose verified constant free rates at the
anchor. General implicit chart discovery, analytic classification on
unverified branches and determination of all possible lifts are outside
this search.

[Program and worksheet](../examples/symbolic-calculus-and-series/coupled-differential-charts)
