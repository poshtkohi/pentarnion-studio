# Exact Gaussian Shapley effects for polynomial responses

Use one exact rational polynomial, a column of real input symbols in the
covariance order, and an exact symmetric positive definite Gaussian
covariance matrix. Supply an exact rational mean column when the law is
noncentral.

~~~penta
syms x y real;
symbolic_matrix C=symexactmatrix("[1,1/2;1/2,1]");
record effects=sympoly("shapley_gaussian_polynomial",x^3,[x;y],
    options(covariance=C));
~~~

For any input subset S, let X and its replica X' share the observed
Gaussian coordinates and draw independent remaining coordinates conditional
on those observations. The covariance block coupling the two replicas is
Sigma[:,S] times inverse(Sigma[S,S]) times Sigma[S,:]. Then the explained
variance is E[f(X)f(X')] minus E[f(X)] squared. The engine evaluates these
mixed Gaussian moments exactly using recursive integration by parts.
It checks every allocation edge for monotonicity and checks the telescoping
variance sum and normalized total. [Dependent-input Shapley effects](https://arxiv.org/abs/1610.02080)
[Gaussian product moments](https://doi.org/10.1093/biomet/12.1-2.134)

The exact scope is 1 to 5 inputs, total response degree at most four, and
at most 96 expanded monomials, subject to resource limits. Singular
covariances, non-Gaussian laws, and general analytic or sampled responses
are outside this calculation. `value` and `effects` give normalized
contributions. `variance_contributions` carries absolute contributions
in the squared response unit. Constant responses have `has_effects=0`
and zero absolute contributions.

In the cubic example, the second variable has no algebraic appearance in
the response but shares statistical information through correlation.
Its exact normalized effect is 5/64, and the direct input's effect is
59/64. The independent quartic interaction splits evenly. [Program and worksheet](../examples/statistics-and-signal-processing/exact-polynomial-gaussian-shapley)
