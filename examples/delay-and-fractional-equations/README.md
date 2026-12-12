# Delay and Fractional Equations

Model systems whose evolution depends on earlier states, earlier derivatives or fractional-order memory. Several projects supply an exact history or manufacture an exact trajectory so you can check the computed result.

## Start here

| Example | What to try |
| --- | --- |
| [Constant delay](constant-delay-history/) | Run `constant-delay-with-known-history.p` to solve a scalar equation with a prescribed history and check known values at successive delay intervals. |
| [Neutral delay](neutral-delay-history/) | Supply the history of both the state and its derivative, then verify that the computed state continues the exact affine history. |
| [State-dependent delay feedback](state-dependent-delay-feedback/) | Compile a feedback law and a state-dependent lag as native callbacks, then check the known trajectory. |
| [Caputo relaxation](fractional-relaxation/) | Start with `half-order-relaxation.p` to compare a half-order relaxation solve with an independent reference and inspect step refinement. |
| [Fractional Pentarnion problem](fractional-manufactured-pentarnion/) | Measure the errors in all five coordinates of a manufactured fractional-order problem with coupled Pentarnion terms. |
| [Certified polynomial delay events](certified-delay-events/) | Verify crossings and grazing contacts against history knots along a supplied polynomial trajectory. |

Open the example's `project.pprj` in Studio and choose **Run File** on a script. Several projects also provide `.pw` worksheets.

[All example categories](../README.md)
