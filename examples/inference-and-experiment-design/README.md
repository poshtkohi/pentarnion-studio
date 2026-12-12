# Inference and Experiment Design

Estimate parameters from observations, check which quantities the data can identify and compare experiments before collecting measurements.

## Start here

| Project | What to explore |
| --- | --- |
| [Finite Bayesian posterior](finite-bayesian-posterior/) | Run `posterior-for-two-coin-hypotheses.p` to see how one observed toss updates two competing bias hypotheses. |
| [Least squares](least-squares/) | Fit a straight line in `main.p`, then estimate a real ODE parameter or fit an ordered Pentarnion residual. |
| [Finite Bayesian experiment design](finite-bayesian-experiment-design/) | Compare candidate experiments by expected information gain for a discrete hypothesis. |
| [Native inference and refits](native-inference-and-refits/) | Explore parallel multistart fits, likelihood profiles and bootstrap bands for the fitted mean. |
| [Exact differential identifiability](exact-differential-identifiability/) | Use symbolic calculations to distinguish identifiable parameter combinations from individually ambiguous parameters. |
| [Trajectory experiment design](trajectory-experiment-design/) | Compare the information supplied by different initial states, inputs and observation schedules. |

Open the chosen project's `project.pprj` in Studio, select a script and choose **Run File**. The exact identifiability example is a useful companion to a numerical fit because it illustrates ambiguity that remains even with ideal observations.

[All example categories](../README.md)
