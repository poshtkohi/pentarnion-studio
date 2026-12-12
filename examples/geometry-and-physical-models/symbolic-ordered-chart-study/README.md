# An ordered quadratic field and a split-polar chart

Run `ordered-chart-study.p` or open `ordered-chart-study.pw` and choose **Run All**.
Both show the six bracketed words in a single field at gamma = 1, inspect the
expanded component equations and Jacobian, and compare the coefficients with
an independent direct evaluation. The quaternion calculation checks
associativity in a second algebra using the same symbolic frontend.

A separate linear radial field supplies a known trajectory. Both split-polar
radii are `exp(2*t)`, which is positive for real time. The zero angles lie on
the open principal branches. The trajectory remains in the original ordered
coefficient basis. Compare the transformed residual with the original-basis
residual obtained by mapping the candidate through the zero-angle chart.
This verifies the radial candidate on the stated branch. The arbitrary dense
quadratic model is used for expansion and display.

The numerical radial solve and exact curve share a figure created across
two worksheet groups. The last group saves a research archive and exports
`ordered-chart-study.png`. Run from a disposable writable directory because
the example overwrites its demonstration archive and PNG. Save the worksheet
and reopen it to review the saved mathematical displays before running again.
Run `replay-study.p` from the same folder in a fresh session to replay the
archive into `ordered-chart-replay`.
