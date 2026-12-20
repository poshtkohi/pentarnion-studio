 {"PENTA-statistics","Statistics","Toolboxes · Statistics",QStringLiteral(R"HELP(
Use the Statistics toolbox to summarise observations, work with probability distributions, estimate uncertainty, fit parameterised models and perform Bayesian or sensitivity analyses. These are the numerical and statistical commands available in Studio.

## Choose a topic

| Topic | What it covers |
| --- | --- |
| [Descriptive Statistics](penta-help://topic/PENTA-statistics-descriptive) | Mean, variance, standard deviation, covariance, quantiles and histograms. |
| [Probability Distributions](penta-help://topic/PENTA-statistics-distributions) | Densities, cumulative probabilities, quantiles and seeded sampling for seventeen distributions. |
| [Bootstrap and Resampling](penta-help://topic/PENTA-statistics-bootstrap) | Independent and dependent bootstrap, built-in statistics, native callbacks and interval conventions. |
| [Model Fitting and Uncertainty](penta-help://topic/PENTA-statistics-inference) | Least squares, robust fitting, likelihood profiles, confidence and prediction summaries. |
| [Bayesian Inference and Experimental Design](penta-help://topic/PENTA-statistics-bayesian) | Finite and continuous posteriors, Gaussian updates, MCMC and information gain. |
| [Sensitivity Analysis](penta-help://topic/PENTA-statistics-sensitivity) | Morris and Sobol experiments, solver-based parameter studies and Shapley variance effects. |

## A first calculation

```p
matrix samples=[1,2,3,4,5,6,7,8];
display(mean(samples),variance(samples),stddev(samples));
display(quantile(samples,[0.25,0.5,0.75]));
```

The sample variance is 6. Use the population flag 1 when the observations are the complete population and the divisor N is appropriate.

Core probability and descriptive statistics primarily use real observations. Model fitting and solver analyses can use their documented algebra-valued workflows, with explicit coordinate representations and statistical assumptions. The [Special Functions](penta-help://topic/PENTA-special-functions) topic covers Gamma, error and related mathematical functions.

Classical hypothesis-test commands such as t-tests, ANOVA, goodness-of-fit tests, distribution fitting, dedicated generalised linear models, and survival analysis remain outside the current built-in toolbox. Further specialised statistical methods require an explicit user algorithm.

Open the [examples under Statistics](examples/statistics/descriptive-and-probability/sample-summary.p) or read the [Statistics guide](docs/statistics.md).
)HELP")},
 {"PENTA-statistics-descriptive","Descriptive Statistics","Toolboxes · Statistics · Sample summaries",QStringLiteral(R"HELP(
Summarise observed real data with a mean, sample variance, standard deviation or quantiles. A data matrix used for covariance has one observation per row and one variable per column.

| Command | Interpretation |
| --- | --- |
| mean(A) or mean(A,dim) | Mean over the first nonsingleton dimension or the selected one-based dimension. |
| variance(x) | Sample variance of a real vector, with divisor N-1. |
| variance(x,1) | Population variance, with divisor N. |
| stddev(x,flag) | Standard deviation with matching normalization. Omit flag for sample standard deviation. |
| covariance(X,flag) | Symmetric covariance matrix, sample by default. Flag 1 uses population normalization. |
| quantile(x,q) | Quantile for real q in [0,1], using type-7 linear interpolation. A vector of probabilities gives a row of quantiles. |
| histogram(x,edges) | Counts, bin centres, edges, density and included/excluded counts. |
| histplot(x,edges) | Draw filled histogram bars. |

The mean and sample variance of observations x are

\[
\bar{x}=\frac{1}{N}\sum_{k=1}^N x_k,\qquad s^2=\frac{1}{N-1}\sum_{k=1}^N(x_k-\bar{x})^2.
\]

Sample variance and covariance require at least two observations. The population convention requires at least one.

```p
matrix observations=[1,2,3,4,5,6,7,8];
assert(variance(observations)==6);
display(quantile(observations,[0,0.25,0.5,0.75,1]));
matrix X=[1,2;2,4;3,6];
display(covariance(X));
record bins=histogram(observations,[0,3,6,9]);
assert(bins.included==8);
```

The histogram includes the right boundary of the final bin. Other bins include their left boundary and exclude their right boundary. Density is the count divided by the number of included observations and the bin width. The result reports excluded samples, which matters when plotting only a selected range.

Open [Sample summaries](examples/statistics/descriptive-and-probability/sample-summary.p). See also [Probability Distributions](penta-help://topic/PENTA-statistics-distributions).
)HELP")},
 {"PENTA-statistics-distributions","Probability Distributions","Toolboxes · Statistics · Probability",QStringLiteral(R"HELP(
Studio provides seventeen real probability-distribution families. The same family and parameters can be reused across density, cumulative probability, inverse CDF and sampling calls.

| Command | Result |
| --- | --- |
| distpdf(family,x,options(...)) | Probability density for a continuous distribution, or mass for a discrete distribution. |
| distcdf(family,x,options(...)) | Cumulative probability at x. |
| distinv(family,p,options(...)) | Inverse cumulative quantile. |
| distrand(family,rows,columns,options(...)) | Record containing sampled values and the seed. |
| normpdf(x,mean,sigma), normcdf(x,mean,sigma), norminv(p,mean,sigma) | Convenience calls with default parameters 0 and 1. |

Supported family names:

| Continuous | Discrete |
| --- | --- |
| normal, uniform, exponential, gamma, lognormal, weibull, beta | bernoulli, binomial |
| student_t, chi_squared, fisher_f, laplace, cauchy, logistic | poisson, negative_binomial |

Pass explicit real parameters using the documented option names, for example location, scale, lower, upper, rate, shape, alpha, beta, df, df1, df2, lambda, trials, probability or successes as appropriate to the selected family.

### Quantiles and seeded sampling

```p
matrix t=distinv("student_t",[0.025,0.5,0.975],options(df=5));
display(t);
display(distcdf("student_t",t,options(df=5)));
record draws=distrand("normal",1,1000,options(location=0,scale=1,seed=42));
display(draws.seed,variance(draws.values));
```

Inverse probabilities must lie strictly between zero and one. For discrete distributions, a quantile is the smallest integer at which the CDF reaches or exceeds the requested probability. Noninteger arguments have zero discrete mass and the discrete CDF uses the integer floor. Unsupported domains or nonrepresentable values raise diagnostics.

An explicit nonnegative seed repeats the sequence on the same supported build. An omitted seed is obtained from the session RNG and reported by distrand. Cross-platform bit-for-bit equality is outside the guarantee.

Open [Distributions and sampling](examples/statistics/descriptive-and-probability/distributions-and-sampling.p). For the detailed parameter and domain contracts consult specs/signal_statistics_extensions_v0_2.txt.
)HELP")},
 {"PENTA-statistics-bootstrap","Bootstrap and Resampling","Toolboxes · Statistics · Resampling",QStringLiteral(R"HELP(
A bootstrap repeatedly resamples observations, applies a statistic to each resample, and summarises the replicate estimates. Choose the sampling assumption before choosing an interval.

| Resampling method | Assumption and operation |
| --- | --- |
| iid | Individual observations are independently and identically distributed. The block length is 1. |
| moving_block | Draw contiguous blocks of a fixed length, without wrapping. |
| circular_block | Fixed-length blocks may wrap from the end to the start. |
| stationary | Continue a block circularly until a random restart, with mean block length selected by block_length. |

Built-in statistic names include mean, median, stddev, variance, min, max and rms. The result contains the estimates, their mean and standard error, lower and upper bounds, confidence, seed and method metadata. Native custom statistics may return one real scalar from a fixed-shape sample and use explicitly supplied trailing parameters.

### Estimate an independent-sample mean interval

```p
matrix samples=[1,2,3,4,5,6,7,8];
record b=bootstrap(samples,options(statistic="mean",
    replicates=1000,confidence=0.95,seed=42));
display(b.mean,b.standard_error,b.lower,b.upper);
```

### Use ordered dependent observations

```p
native function real shifted_mean(matrix<1,8> values,real offset){
    matrix<1,1> total=sum(values);
    return total(1)/8+offset;
}
vector observed=[1,1.2,1.1,1.4,1.3,1.5,1.6,1.4];
record block=bootstrap(observed,options(statistic=shifted_mean,
    parameters=options(offset=0),method="moving_block",block_length=3,
    replicates=512,confidence=0.95,seed=42,threads=4));
display(block.original,block.lower,block.upper);
```

The extended bootstrap supports percentile and basic intervals. Native custom callbacks have fixed-shape and work limits. Block methods retain local dependence under a stationary sampling assumption. The block length must be justified for the scientific problem, and empirical intervals by themselves do not establish nominal coverage. BCa and studentized intervals are outside the current support.

Open [IID bootstrap](examples/statistics/resampling/iid-bootstrap.p) and [Dependent block bootstrap](examples/statistics/resampling/dependent-block-bootstrap.p) for reproducible examples.
)HELP")},
 {"PENTA-statistics-inference","Model Fitting and Uncertainty","Toolboxes · Statistics · Model-based inference",QStringLiteral(R"HELP(
Use native residual functions to estimate real parameters of a model. Curve fitting is a suitable route for a user-declared linear or nonlinear scalar response. Dedicated solver fitting commands extend this workflow to supported ordinary and partial differential equations.

| Command family | Use |
| --- | --- |
| curvefit, lsqfit, lsqnonlin | Native least-squares fitting with optional bounds and weights. Methods include lm and dogleg. Huber, soft_l1 and Cauchy losses are available. |
| odefit, odefitbootstrap, pdemultistartfit | Supported solver-based fitting and refit ensembles. |
| profilefit, profileinterval, fitbootstrap, multistartfit | Parameter profiles, bootstrap refits, multi-start exploration and sampled parameter regions. |
| propagateprediction, predictionbands | Evaluate an ensemble of parameters and obtain fitted-mean or future-observation prediction summaries. |
| identifiability, structuralidentifiability, coveragefit | Practical or structural identifiability and coverage experiments under their documented assumptions. |

### Fit a line

```p
native function real line_model(real intercept,real slope,real x){
    return intercept+slope*x;
}
vector xdata=0:4;
vector ydata=[1.1,2.8,5.1,7.2,8.8];
record fitted=curvefit(line_model,[0,0],xdata,ydata,
    options(method="lm",jacobian="analytic",covariance=1));
assert(fitted.converged);
display(fitted.x,fitted.covariance_assumption);
```

The fitted parameters are approximately 1.04 and 1.98. A local covariance estimate addresses the documented local linearisation and noise assumptions. It is distinct from a global identifiability guarantee.

For prediction uncertainty, fitted-mean bands describe uncertainty in the response curve. Future-observation bands additionally account for explicit observation noise. Available likelihood models include Gaussian, lognormal, Student t and Poisson under the relevant commands. Finite-grid confidence or prediction summaries require adequate sampling, model and noise assumptions.

Open [Curve fitting](examples/statistics/fitting-and-inference/curve-fitting.p) and [Fitted and future prediction bands](examples/statistics-and-signal-processing/native-uncertainty/fitted-and-future-prediction-bands.p). See the [Optimisation](penta-help://topic/PENTA-optimisation) toolbox for numerical algorithms.
)HELP")},
 {"PENTA-statistics-bayesian","Bayesian Inference and Experimental Design","Toolboxes · Statistics · Posterior inference",QStringLiteral(R"HELP(
A Bayesian update conditions a prior on supplied observations or likelihoods. Studio exposes explicit finite posterior updates, linear Gaussian updates, continuous posterior sampling and experimental design.

| Command | Use |
| --- | --- |
| bayes_discrete | Normalize explicit prior and log-likelihood weights on finite candidate hypotheses. |
| bayes_linear_gaussian, bayes_gaussian_hierarchical | Condition a Gaussian model using supplied mean, covariance, design and noise. |
| bayes_metropolis, bayes_slice | Sample continuous posteriors using multiple native chains. |
| bayes_hmc, bayes_hierarchical_hmc | Native Hamiltonian sampling for supported differentiable posteriors and hierarchical Gaussian models. |
| bayes_design, bayes_adaptive_design, bayes_gaussian_design, bayes_gaussian_schedule, bayes_trajectory_design | Compare candidate experiments and schedules using documented information-gain calculations. |

### Condition a Gaussian model

```p
matrix eye2=[1,0;0,1];
matrix noise=[2,1;1,2];
matrix observed=[1;-1];
record posterior=bayes_linear_gaussian([0;0],eye2,eye2,observed,noise);
assert(abs(posterior.mean(1)-0.5)<1e-12);
display(posterior.mean,posterior.covariance);
```

The dense noise covariance accounts for correlated observation errors. The prior and noise covariance must satisfy the documented positive-definiteness requirements.

### Sample a continuous target

```p
native function real log_target(real x){
    return -.5*x*x-.125*x*x*x*x;
}
record fit=bayes_metropolis(@log_target,[-2;-.5;.5;2],
    options(seed=14,warmup=500,draws=2000));
display(fit.rhat,fit.bulk_ess);
```

Inspect the chain diagnostics and effective sample sizes. Several independent chains and adequate exploration are important. Numerical convergence diagnostics do not constitute a proof of posterior correctness for an arbitrary target.

Open [Gaussian inference and sensitivity](examples/statistics/fitting-and-inference/gaussian-inference-and-sensitivity.p) or [Continuous Gaussian inference](examples/inference-and-experiment-design/continuous-gaussian-inference-and-design/correlated-gaussian-observations.p).
)HELP")},
 {"PENTA-statistics-sensitivity","Sensitivity Analysis","Toolboxes · Statistics · Variance attribution",QStringLiteral(R"HELP(
Sensitivity analysis measures how varying specified inputs affects the outputs of a model. Different indices answer different questions and require different statistical assumptions.

| Command | Use |
| --- | --- |
| sensitivity(...,options(method="morris")) | Elementary-effect screening over specified input ranges. |
| sensitivity(...,options(method="sobol")) | Finite-sample first-order and total-order variance estimates for independent uniform input ranges. |
| modelsensitivity | Native parameter experiments for supported ODE, map and PDE summaries. |
| shapley_gaussian, shapley_gaussian_quadratic | Variance attribution for documented linear or quadratic responses with correlated Gaussian inputs. |
| sympoly("shapley_gaussian_polynomial",...) | Exact rational Gaussian polynomial Shapley calculations in documented degrees and dimensions. |
| symadvanced("shapley_finite",...) | Exact variance attribution on a finite dependent joint support. |

### Estimate variance effects

```p
native function real response(real x,real y){
    return x+2*y;
}
record result=sensitivity(response,[-1,-1],[1,1],
    options(method="sobol",samples=1024,seed=42));
display(result.first_order,result.total_order);
```

Use adequate sample counts, a recorded seed and the documented independent-input model. Numerical estimates may vary and need not lie exactly in [0,1]. Set optional matched-row bootstrap options for interval summaries.

### Correlated Gaussian inputs

```p
record effects=shapley_gaussian([1;2],[1,.5;.5,1]);
display(effects.effects);
```

For dependent inputs, the covariance and joint distribution assumptions change the attribution. Shapley calculations make the model structure and conditioning assumptions explicit.

Open [Gaussian inference and sensitivity](examples/statistics/fitting-and-inference/gaussian-inference-and-sensitivity.p) or [Global sensitivity analysis](examples/statistics-and-signal-processing/global-sensitivity/sobol_interactions.p). See specs/research_v0_2.txt for work, shape and model restrictions.
)HELP")},

