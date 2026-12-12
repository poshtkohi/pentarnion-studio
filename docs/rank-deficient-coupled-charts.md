# Rank-deficient coupled differential charts

```p
syms x v a y w b real;
record family=sympoly("differential_characteristic_decompose",
    [v-y*w;a-w^2-y*b],[x,v,a;y,w,b]);
```

Studio tests reduced Jacobian minors when a full-rank chart cannot
describe the remaining locus. A nonzero minor solves the corresponding
top-jet rates. The unselected rates are represented by independent
controls and, when the equations need them, their derivative jets.
Studio checks all retained constraints for tangency. It also substitutes
the reconstructed jets into every original equation and proves exact
membership in the localized chart ideal with the controls as independent
indeterminates. A chart only certifies arbitrary controls when all
those identities hold. A zero-pivot branch goes back through projection
and chart search.

The example leaves `b` free and gives `a=w^2+y*b` on `v=y*w`. The
`free_rate_component_count` field counts the verified components that
contain independent controls. Each component reports its drift,
control fields, and reconstructing jet formulas. The split's
`arbitrary_control_jet_identity` gives the exact residual certificates.
Analytic controls give a local analytic trajectory through a compatible
point in the regular domain. The same identities apply to smooth controls
with enough derivatives for the source system.

## A specific analytic trajectory

```p
record lift=sympoly("dae_analytic_lift",[v-y*w;a-w^2-y*b],
    [x,v,a;y,w,b],options(initial_jet=symexactmatrix("[0,2,7;1,2,3]")));
```

The automatic contact search may select a constant rate for a free chart
coordinate. It uses the supplied next jet when available and zero
otherwise. It verifies all contact equations and checks that the chosen
rates reproduce the entire anchor. A chart using `w` selects `w'=3`.
A chart using `v` selects `v'=7`. The `free_chart_rate_count` and the proof's
`chosen_constant_free_rates` report the selection. Uniqueness applies
to the resulting explicit chart ODE with that choice.

The search retains the eight-symbol limit, including controls,
their needed derivatives, and a localization variable where applicable.
If a free-rate chart fails its identities, the kernel can [eliminate the
control jets to discover hidden constraints](hidden-constraints-and-free-rates.md)
and retry. Growth beyond the work allowance, a condition involving only the
remaining controls, or a locus without a supported chart can leave a partial
result. For the analytic lift, the bounded search uses rational graphs
and verifies the chosen trajectory. Other choices of analytic free rates
can give other trajectories through the same jet.

[Program and worksheet](../examples/differential-algebraic-equations/rank-deficient-coupled-systems)
