# Gaussian observation schedule

`bayes_gaussian_schedule(prior_covariance,H,noise,observation_count)`
selects a fixed number of rows from `H`. A row describes one candidate
linear observation of the unknown Gaussian parameters. Supply a square,
positive-definite parameter covariance and the positive-definite noise
covariance for the full observation pool. Selected rows retain their
full noise submatrix, including off-diagonal terms.

The objective is the expected reduction in posterior entropy, in nats.
For a selected row set `S` it equals half the log determinant of
`I + L_S^(-1) H_S C H_S^T L_S^(-T)`, where `C` is the parameter
covariance and `L_S L_S^T = R_S` is the Cholesky factorization of the
selected noise covariance. The implementation uses triangular solves.

The solver enumerates all subsets of the requested size, up to 4096
subsets and 64 candidate rows and parameters, under the configured work
limit. Results include the one-based `best_indices`, `information_gain`
and `schedules_checked`. `has_runner_up` indicates whether
`runner_up_information` is available. Exact ties in the computed scores
retain the lexicographically first subset. The ranking uses ordinary
floating-point arithmetic. Compare both scores when the gap is small.

The supplied rows can correspond to times, measured components or input
protocols that share a linear observation model. The search covers the
given finite pool at fixed cardinality. Observation times and models are
supplied by the caller.

[Program and worksheet](../examples/inference-and-experiment-design/gaussian-observation-schedule)