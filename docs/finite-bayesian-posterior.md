# Finite-support Bayesian updates

Use <code>bayes_discrete(prior_weights, log_likelihood[, candidates][, options])</code>
when the possible hypotheses are an explicit finite list. Prior weights are
nonnegative and normalized internally. Use one finite log-likelihood per
candidate and an optional <code>impossible</code> zero-or-one mask for exact
zero likelihood. A zero prior remains zero. The update reports a domain error
if no positive-prior candidate admits the data.

The result contains normalized <code>prior</code> and <code>posterior</code>
columns, the one-based <code>map_index</code>, and <code>log_evidence</code>
for the normalized prior. Evidence comparisons require log-likelihoods
with the same applicable normalizing constants. A common offset in the
log-likelihood changes the evidence by that offset. It leaves the posterior
unchanged within the precision of the supplied data.

An optional candidate matrix supplies one row per hypothesis. The report
then includes a posterior mean row and a population covariance matrix.
<code>entropy</code> uses natural logarithms and <code>effective_count</code>
is the inverse sum of squared posterior probabilities.
<code>rounded_zero_count</code> counts eligible hypotheses whose posterior
underflows to zero in the reported real coordinates. The
<code>normalization_error</code> measures the sum of the reported rounded
posterior weights against one.

The kernel uses shifted log-sum-exp with compensated sums for at most
100,000 hypotheses and 32 candidate columns. The active coordinate,
native work and cancellation budgets apply. This is inference on a
specified finite distribution. The result is a numerical point calculation.

The [two-coin benchmark](../examples/inference-and-experiment-design/finite-bayesian-posterior) reproduces a
closed-form posterior, mean, covariance and evidence in a script and worksheet.

