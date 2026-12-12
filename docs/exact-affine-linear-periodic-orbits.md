# Exact periodic classification of rational affine-linear flows

Use `sympoly("classify_affine_linear_orbits", F, X)` for up to eight real states. Supply a rational affine-linear field $F=Ax+b$ and its declared state column $X$. The operation uses exact rational arithmetic, FLINT polynomial factorization and exact Sturm isolation. The classification covers all initial states and all positive periods.

## Equilibria and oscillator modes

If $Ax=-b$ is inconsistent, no periodic trajectory exists. The average over a full period would solve that equation. Studio retains an exact left-nullspace inconsistency certificate.

Otherwise choose the particular equilibrium $\bar x$ in the report, and set $S=-A^2$. The solution is nonconstant and periodic precisely when its initial state is $\bar x+c+\sum_i v_i$, where $Ac=0$, every active $v_i\ne0$ satisfies $(S-s_i I)v_i=0$ for a positive real root $s_i$, and the selected angular frequencies $\sqrt{s_i}$ belong to one commensurate class. The trajectory added by that mode is

$$
\cos(\sqrt{s_i}t)v_i + \frac{\sin(\sqrt{s_i}t)}{\sqrt{s_i}}Av_i .
$$

These are ordinary eigenspaces. Generalized Jordan modes give polynomial factors in time and cannot be periodic. For an irreducible factor $p$ of the characteristic polynomial of $S$, $\dim_{\mathbb Q}\ker p(S)$ divided by $\deg(p)$ is the geometric dimension at each of its roots. This follows by separating the distinct roots of $p$ over its splitting field. The kernel computation and the characteristic factorization use exact identities.

## Resonances and least periods

Positive squared frequencies $s_a,s_b$ are commensurate when $s_b=r^2s_a$ for a positive rational $r$. If $p,q$ are their monic minimal polynomials and $d$ their common degree, this is possible only when $q(s)=r^{2d}p(s/r^2)$. The constant coefficients determine $r$ uniquely, and Studio verifies every coefficient. Positive scaling preserves the order of the positive roots, so matching their one-based order identifies exactly which roots are related.

Distinct roots of a single irreducible polynomial cannot have a positive nonunit rational ratio. A Galois automorphism taking one root to the other would multiply it by that ratio on each iteration. The automorphism has finite order, so that ratio would have to be one.

For a nonempty active subset in a commensurate class, write its frequencies as $r_i\sqrt{s_*}$ using the class reference root. Let $M$ be the least common multiple of the denominators of the selected ratios and $g$ the greatest common divisor of the integers $Mr_i$. The exact least period is $2M\pi/(g\sqrt{s_*})$. A selection that mixes classes has no positive return time common to all its modes.

The `value` table shows the mode number, lower and upper isolating bounds on its squared frequency, and the dimension of its real eigenspace. `proof_report` carries the exact root polynomial and interval, the matrix, the equilibrium kernel, the resonance ratios and every nonempty periodic support with its least-period multiplier. A support specifies which oscillators are active. Each eligible support represents a family of periodic trajectories with varying phases and amplitudes.

[Program and worksheet](../examples/validated-dynamics/exact-affine-linear-orbits)
