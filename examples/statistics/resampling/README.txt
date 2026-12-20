STATISTICAL RESAMPLING AND UNCERTAINTY

Open project.pprj in Studio, then run either script from the Project panel.

iid-bootstrap.p computes a seeded percentile interval for the sample mean and
checks exact constant-data resampling, seed reporting and replay.
dependent-block-bootstrap.p compiles a scalar statistic, applies moving-block
resampling to eight ordered observations, and verifies a runtime parameter
change reproduces the same stream after accounting for the statistic's offset.
The native callback requires the configured native compiler.

The IID method assumes independent observations. The block method retains
local order and assumes a suitable stationary dependence structure. Its block
length requires scientific justification. Reported intervals are finite-resample
estimates rather than certified coverage guarantees.