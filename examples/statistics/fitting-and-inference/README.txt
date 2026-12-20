STATISTICAL FITTING AND INFERENCE

Open project.pprj in Studio, then run either script from the Project panel.

curve-fitting.p fits a line with an analytic Jacobian, reports the local
parameter covariance, and demonstrates a Huber robust location estimate in the
presence of an outlier. It requires the configured native compiler and the
numerical fitting module. gaussian-inference-and-sensitivity.p uses a correlated
Gaussian observation model, checks the posterior and prediction against exact
reference values, compares two experimental designs, and allocates response
variance between correlated Gaussian inputs with Shapley effects.

Local fit covariance is conditional on the selected model and assumptions.
Bayesian posterior quantities depend on the stated prior and observation
covariance; sensitivity effects are relative to the specified input model.