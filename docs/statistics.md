# Statistics

The Statistics toolbox collects the scientific statistical operations already available in Studio.
It covers descriptive summaries, probability distributions and seeded simulation, bootstrap
uncertainty, native parameter fitting, Bayesian inference, experiment design and sensitivity.
Use **Help → Toolboxes → Statistics** to choose a topic. Copilot retrieves these same local
references for statistics questions.

The toolbox is independent of the optional machine learning provider. It can be useful alongside
the Machine Learning, Optimisation, Special Functions and scientific-computing toolboxes.
The methods have their documented real-coordinate assumptions. Mathematical coverage and
statistical validity depend on the selected model, data and method.

## Descriptive statistics and histograms

Use finite real observations. The first nonsingleton dimension is the default reduction dimension
for `mean`. The following dedicated statistical summaries use the documented real sample vector
or observation matrix.

| Operation | Syntax and convention |
| --- | --- |
| Mean | `mean(A)` or `mean(A,dimension)` |
| Variance | `variance(x[,population_flag])`; default flag 0 divides by N-1; flag 1 divides by N |
| Standard deviation | `stddev(x[,population_flag])`; same denominator convention |
| Covariance matrix | `covariance(X[,population_flag])`; observations are rows, variables are columns |
| Quantiles | `quantile(x,q)`; type-7 linear interpolation at index 1+(N-1)q |
| Histogram | `histogram(x,edges)`; returns counts, edges, centers, density, included, excluded |
| Histogram figure | `histplot(x,edges)`; run in Studio when interactive graphics are requested |

The sample variance and covariance need at least two observations. Population variance allows
one observation. Quantile probabilities lie in [0,1]. Histogram bins include the left edge and
exclude the right edge, except the final bin which includes its right edge. The density is
normalized by included observations and bin width.

```p
vector x=[1,2,3,4,5,6,7,8];
real sample_variance=variance(x);
matrix q=quantile(x,[0,0.25,0.5,0.75,1]);
matrix C=covariance([1,2;2,4;3,6]);
record bins=histogram(x,[1,3,5,7,8]);
assert(sample_variance==6);
assert(abs(q(3)-4.5)<1e-12);
assert(abs(C(1,2)-2)<1e-12);
assert(bins.included==8);
display(sample_variance,q,C,bins.counts);
```

For algebra-valued observations, explicitly choose a real coefficient, a separately defined
real scalar invariant, or a real matrix of declared basis coordinates for the statistical routine.
That calculation has the chosen coordinate or invariant interpretation. The toolbox does not infer
a probability density, ordering, covariance or inner product for a whole arbitrary algebra element.

[Descriptive statistics project](../examples/statistics/descriptive-and-probability/sample-summary.p)

## Probability distributions and seeded sampling

Use a real argument or real matrix and provide distribution parameters by name.

- `distpdf(family,x[,options(...)])` evaluates a probability density or discrete mass.
- `distcdf(family,x[,options(...)])` evaluates cumulative probability.
- `distinv(family,p[,options(...)])` inverts the cumulative probability.
- `distrand(family,rows,columns[,options(seed=...,... )])` returns a record with
  `values`, `seed`, `distribution` and `method`.

The 17 supported families are normal, uniform, exponential, gamma, lognormal, Weibull, beta,
Student-t, chi-squared, Fisher F, Poisson, binomial, Bernoulli, negative binomial, Laplace, Cauchy
and logistic. Use their exact lowercase identifiers below.

| Family identifier | Selected options |
| --- | --- |
| `normal`, `lognormal`, `laplace`, `cauchy`, `logistic` | `location`, `scale` |
| `uniform` | `lower`, `upper` |
| `exponential` | `rate` |
| `gamma`, `weibull` | `shape`, `scale` |
| `beta` | `alpha`, `beta` |
| `student_t`, `chi_squared` | `df` |
| `fisher_f` | `df1`, `df2` |
| `poisson` | `lambda` |
| `binomial` | `trials`, `probability` |
| `bernoulli` | `probability` |
| `negative_binomial` | `successes`, `probability` |

The options parser checks parameter domains. Inverse probabilities lie strictly in (0,1) when
a finite result is required. A discrete inverse is the smallest integer count whose CDF is at
least the supplied probability. Discrete PDF values at noninteger arguments are zero. Noninteger
discrete CDF arguments are floored. The legacy normal helpers `normpdf`, `normcdf` and
`norminv` remain available with arguments `x[,mean,sigma]`.

```p
matrix p=[0.025,0.5,0.975];
matrix q=distinv("student_t",p,options(df=5));
matrix restored=distcdf("student_t",q,options(df=5));
assert(norm(restored-p)<1e-10);
record sample=distrand("student_t",1,100,options(df=5,seed=42));
record replay=distrand("student_t",1,100,options(df=5,seed=42));
assert(norm(sample.values-replay.values)==0);
display(q,sample.seed);
```

A reported seed lets the same build reproduce its own distribution draws. An omitted seed is
drawn from Studio's shared session RNG and recorded in the result. Bitwise identity across
different native-library versions or platforms is not promised.

[Probability distribution project](../examples/statistics/descriptive-and-probability/distributions-and-sampling.p)

## Bootstrap and dependent observations

Use `bootstrap(samples,options(...))` to resample a real sample. Built-in statistic names are
`mean`, `median`, `stddev`, `variance`, `min`, `max` and `rms` in the extended native API.
Options include `replicates`, `seed`, `statistic`, `confidence`, `method`, `block_length`,
`interval`, `parameters` and `threads` as applicable. Explicitly choose resampling and interval
type when working with dependent data.

| Method | Resampling |
| --- | --- |
| `iid` | Independently draw sample coordinates with replacement |
| `moving_block` | Draw contiguous blocks with valid nonwrapping starts |
| `circular_block` | Draw contiguous blocks on the circular index set |
| `stationary` | Continue around the circular index set with random block restarts |

The independent method uses block length 1. The dependent methods preserve ordering within
resampled blocks and require a scientifically chosen length and a suitable dependence model.
The interval choices are `percentile` and `basic`. A bootstrap interval is an empirical
uncertainty estimate. Bias-corrected and accelerated (BCa) and studentized intervals are not
built-in options.

```p
vector x=[1,2,3,4,5,6,7,8];
record b=bootstrap(x,options(statistic="mean",replicates=200,
    seed=42,confidence=.95));
display(b.lower,b.upper,b.standard_error,b.seed);

record dependent=bootstrap(x,options(statistic="mean",method="moving_block",
    block_length=3,replicates=200,seed=42,interval="percentile",threads=2));
display(dependent.lower,dependent.upper,dependent.assumption);
```

A custom native statistic can receive a fixed-shape real sample matrix and named trailing
scalar parameters. It is compiled and cached using the existing native callback system.
The following example adds a runtime parameter to the resampled mean.

```p
native function real shifted_mean(matrix<1,8> values, real offset) {
    matrix<1,1> total=sum(values);
    return total(1)/8+offset;
}
vector samples=[1,1.2,1.1,1.4,1.3,1.5,1.6,1.4];
record b=bootstrap(samples,options(statistic=shifted_mean,
    parameters=options(offset=1),method="circular_block",block_length=3,
    replicates=256,seed=42,threads=2));
display(b.original,b.lower,b.upper,b.cache_key);
```

The extended result includes `original`, `estimates`, `lower`, `upper`, `mean`,
`standard_error`, `confidence`, `replicates`, `seed`, `method`, `statistic`,
`block_length`, `resampling`, `assumption` and relevant native-cache and work metadata.
The fixed-shape native callback shares the existing native-resource limits. Use the larger
bounded real-vector path for built-in statistics when no custom callback is required.

[IID bootstrap](../examples/statistics/resampling/iid-bootstrap.p) ·
[Dependent block bootstrap](../examples/statistics/resampling/dependent-block-bootstrap.p)

## Native parameter fitting and statistical uncertainty

Studio offers native Ceres-based `curvefit`, `lsqfit`, `lsqnonlin` and `odefit` workflows.
A researcher supplies a real-coordinate native model or residual callback and the data.
Linear regression can be expressed directly as a native curve model.

```p
native function real line_model(real intercept, real slope, real x) {
    return intercept+slope*x;
}
vector x=0:4;
vector y=[1.1,2.8,5.1,7.2,8.8];
record fit=curvefit(line_model,[0,0],x,y,
    options(method="lm",jacobian="analytic",covariance=1));
assert(fit.converged);
assert(norm(fit.x-[1.04,1.98])<1e-7);
display(fit.x,fit.covariance_valid);
```

Available independent residual losses include Huber, soft L1 and Cauchy.
A local covariance estimate depends on full-rank local linearisation, the stated noise assumptions
and the conditions of the fit. Active bounds, robust losses or deficient rank can make covariance
unavailable. The estimate does not establish parameter uniqueness.

For model refits and uncertainty, consult the documented `odemultistartfit`, `odeprofilefit`,
`odefitbootstrap`, corresponding PDE refit methods, `predictionbands`, `propagateprediction`
and `profileinterval` operations. The fitting and inference specifications distinguish descriptive
SSE, Gaussian/lognormal known-variance models, Student-t known-scale models and Poisson deviance.
The prediction-band API separates parameter uncertainty in fitted values from future-observation
noise. Profile confidence thresholds require the corresponding likelihood assumptions.

[Native curve-fitting project](../examples/statistics/fitting-and-inference/curve-fitting.p)

For the full signatures and limitations see
[solver refits](../specs/solver_refits_v0_2.txt) and
[inference and uncertainty](../specs/inference_uncertainty_v0_2.txt).

## Bayesian inference and experimental design

The statistical engine supports explicitly specified real-coordinate models.

- `bayes_discrete` updates finite-hypothesis prior weights with log likelihoods.
- `bayes_linear_gaussian` performs continuous linear Gaussian conditioning with stated prior
  and observation covariances. `bayes_gaussian_hierarchical` adds shared and experiment-local
  effects in its documented conjugate model.
- `bayes_metropolis`, `bayes_slice`, `bayes_hmc` and `bayes_hierarchical_hmc` provide
  supported continuous posterior samplers.
- `bayes_design`, `bayes_adaptive_design`, `bayes_gaussian_design`, `bayes_gaussian_schedule`
  and `bayes_trajectory_design` compare explicitly specified experimental designs.

In this two-dimensional Gaussian example, the observations have correlated errors.

```p
matrix I=[1,0;0,1];
matrix R=[2,1;1,2];
record post=bayes_linear_gaussian([0;0],I,I,[1;-1],R);
assert(abs(post.mean(1)-0.5)<1e-12);
assert(abs(post.mean(2)+0.5)<1e-12);
display(post.mean,post.covariance);
```

Conjugate Gaussian conditioning uses matrix factorizations and a covariance update. MCMC posterior
samples and diagnostics are simulation estimates, not exact convergence guarantees. Inspect the
chain histories, R-hat, effective sample size and method-specific diagnostics. State the prior,
likelihood, support, starting points, seed and numerical options.

[Finite Bayesian posterior](finite-bayesian-posterior.md) ·
[Continuous Gaussian inference](continuous-gaussian-inference.md) ·
[Hamiltonian Bayesian sampling](hamiltonian-bayesian-inference.md)

## Global sensitivity and Shapley effects

For a scalar linear Gaussian response, `shapley_gaussian(coefficients,covariance)` partitions
the response variance among variables using their joint covariance. The effect uses the specified
conditional-mean variance model and includes correlation.

```p
record effects=shapley_gaussian([1;2],[1,0.5;0.5,1]);
assert(abs(effects.effects(1)+effects.effects(2)-1)<1e-12);
display(effects.effects,effects.response_variance);
```

Separate quadratic, polynomial, Student-t, finite-support and polynomial-density Shapley
workflows are documented in their respective Help entries. These methods require the specified
response and probability-distribution class. An input's variance contribution is not a claim of
causation.

[Gaussian inference and sensitivity project](../examples/statistics/fitting-and-inference/gaussian-inference-and-sensitivity.p) ·
[Gaussian Shapley effects](gaussian-shapley-effects.md)

## Scope and interoperability

This Help section organizes the existing numerical facilities. Dedicated classical routines
such as MATLAB-style `ttest`, `ttest2`, `anova1`, `fitlm`, `fitglm`, `fitdist`, `pca`, `kmeans`,
`ksdensity`, and survival-analysis procedures are not supplied as built-in commands by this toolbox.
A statistical procedure implemented using the documented primitives requires the correct method,
assumptions, calibration and verification. Copilot should use actual Studio names and signatures
and explain when an equivalent dedicated API is unavailable.

For complete implementation contracts and resource bounds see
[science and data](../specs/science_data_v0_2.txt) and
[signal and statistics extensions](../specs/signal_statistics_extensions_v0_2.txt).

