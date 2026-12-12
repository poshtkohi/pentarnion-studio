# Adaptive Bayesian experiment design

`bayes_adaptive_design(prior,likelihoods,outcomes,horizon[,options(...)])`
chooses experiments sequentially to maximize expected information gain
in nats from a finite set of hypotheses. The next experiment can depend
on the previous observations.

Use the same input as `bayes_design`: one nonnegative prior weight per
hypothesis and one likelihood row per hypothesis. Columns are grouped
by experiment, each group containing all outcome probabilities in the
same order. Each group sums to one. The likelihood for an experiment
is conditional on the hypothesis and independent of past outcomes
given that hypothesis and the next experiment. This includes repeated
use when `repeat=1`. Each design is available once per path by default.

The solver evaluates every eligible first experiment and applies the
same recursion to each outcome with positive predictive probability.
It adds current information gain to the predictive-probability weighted
future gain. Histories with the same experiment–outcome counts share
a subproblem. The policy is exhaustive over the supplied designs and
the stated finite horizon, and uses numerical probability arithmetic.
Tightly tied scores can reflect rounding.

Use a horizon of 1–6. The likelihood input allows up to 4,096
hypotheses, 64 designs, 32 outcomes, and 1,000,000 likelihood entries.
Work and output limits apply. Optional `max_native_operations` and
`max_policy_nodes` reduce or configure those limits within the host
allowances. A resource-limited run returns a diagnostic.

The columns of `policy` are node, parent, outcome at the parent,
chosen design, depth, probability conditional on the parent, posterior
entropy at this node, and optimal additional information gain. Node
and design numbering starts at one. The root uses parent and outcome
zero, and terminal nodes use design zero. `root_information` gives
the best attainable gain for each first experiment. Read `best_index`,
`information_gain` and `expected_entropy` for the recommended first
design and its scores. A prior concentrated on one hypothesis has zero
entropy, so the root is terminal and best_index is zero.

[Program and worksheet](../examples/inference-and-experiment-design/adaptive-bayesian-experiment-design)
