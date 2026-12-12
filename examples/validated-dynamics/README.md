# Validated Dynamics

Use exact or interval-based checks to establish claims about a flow, an invariant region or a periodic orbit. Each certificate is tied to the time interval, initial region or other conditions supplied by the example.

## Start here

| Example | What to try |
| --- | --- |
| [Certified affine flow](certified-affine-linear-flow/) | Run `certified-affine-linear-flow.p` to enclose every trajectory from an initial box over a specified time interval. |
| [Trapping region](certified-trapping-region/) | Check that a polynomial field points strictly inward on each edge of a rectangle, then test a field that violates forward invariance. |
| [Certified planar cycle](certified-periodic-orbit/) | Prove existence, uniqueness and stability of a periodic orbit in a specified annulus and compare with a known period. |
| [Exclude periodic orbits in a box](certified-box-periodic-exclusion/) | Use a signed drift or a divergence bound to rule out periodic trajectories contained in the chosen region. |
| [Validated local return map](validated-return-map-derivatives/) | Verify a return derivative on a transverse section and check how the solver reports a tangential section. |
| [Tiered numerical evidence](tiered-ode-verification/) | Screen trajectory candidates, repeat selected cases with tighter tolerances and inspect the stored shooting and Floquet diagnostics. |

Open the example's `project.pprj` and choose **Run File** on the script. Check the reported evidence and its assumptions before applying the conclusion to a different region or parameter range.

[All example categories](../README.md)
