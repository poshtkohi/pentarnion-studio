# Quaternion ODE benchmarks

The trigonometric cubic is the worked quaternion ODE in the short Studio methods paper. The elliptic cubic and the quaternion sine ODE are supplementary examples. All three use implicit BDF integration with an automatically differentiated Jacobian. Each benchmark includes an independent trajectory reference, an exact proof of all 16 Jacobian entries and a numerical check of the compiled derivative. [Jacobian checks](#state-jacobian-checks) · [Integration errors](#numerical-results)

| Benchmark | Numerical script | Exact symbolic script | Independent reference | Figure |
| --- | --- | --- | --- | --- |
| [Trigonometric cubic](#trigonometric-cubic) | [Run the ODE](01-cubic-trigonometric.p) | [Verify the identities](01-cubic-trigonometric-symbolic-verification.p) | Closed form evaluated in the numerical script | [Orbit and errors](figures/quaternion-cubic-trigonometric.png) |
| [Elliptic cubic](#elliptic-cubic) | [Run the ODE](02-cubic-elliptic.p) | [Verify the identities](02-cubic-elliptic-symbolic-verification.p) | [Generator](reference/generate-elliptic-reference.cpp) · [CSV](reference/elliptic-reference.csv) | [Orbit and errors](figures/quaternion-cubic-elliptic.png) |
| [Quaternion sine ODE](#quaternion-sine-ode) | [Run the ODE](03-quaternion-sine.p) | [Verify the identities](03-quaternion-sine-symbolic-verification.p) | [Generator](reference/generate-quaternion-sine-reference.py) · [CSV](reference/quaternion-sine-reference.csv) | [Meridian returns and errors](figures/quaternion-sine.png) |

## Run the project

1. On Windows, install [Pentarnion Studio 1.0](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0). On Linux, follow the [source build guide](../../../docs/BUILDING.md#linux-development-build).
2. Copy this project to a writable folder with `figures/` and `reference/` intact. Open [quaternion-ode.pprj](quaternion-ode.pprj), choose a script, and select **Run File**. Each numerical script writes a 300 dpi PNG in `figures/` and a CSV of [Jacobian checks](#state-jacobian-checks) in the project root. The trigonometric script also writes [solver statistics](trigonometric-bdf.csv). Rerunning a script replaces its outputs.
3. For all 24 sine samples, run the [numerical tests](tests/test_numerical_jacobians.py) below or select each [sine group](#sine-jacobian) in Studio. The project uses language version `0.2` and the native symbolic workflow module.

The numerical runs use the Studio native toolchain. Boost and NumPy are needed only to regenerate the independent reference tables. Each symbolic script runs in a fresh project or directly from the command line and reads no reference CSV.

```sh
penta-check --language-version 0.2 -- 01-cubic-trigonometric-symbolic-verification.p
penta-run --language-version 0.2 -- 01-cubic-trigonometric-symbolic-verification.p
python tests/test_symbolic_verification.py --penta-run penta-run --penta-check penta-check
python tests/test_numerical_jacobians.py --penta-run penta-run
```

The [symbolic tests](tests/test_symbolic_verification.py) check individual proof statuses in clean directories and run the original [half-angle](tests/trigonometric-half-angle-reference.p) and [elliptic ideal](tests/elliptic-ideal-reference.p) proofs as regressions. The tests deliberately change coefficient order, the order of factors in the Jacobian, clock scaling, principal branches and exact inputs to check that the verifiers reject incorrect claims. The [backend fixture](tests/check-symbolic-backend.p) checks exact arithmetic and guard handling.

The [numerical tests](tests/test_numerical_jacobians.py) run the elliptic cubic and all three sine groups in temporary folders. They check sample times and errors, confirm that BDF requested the generated Jacobian and require Studio to reject deliberately incorrect derivatives. Both test suites use only the Python standard library and the Studio tools. On Windows, if the native compiler reports that its cache path is too long, set `TEMP` and `TMP` to a short writable path before running the tests.

## Hamilton conventions and comparison

Use the ordered basis $(1,i,j,k)$ with $i^2=j^2=k^2=ijk=-1$. Quaternion multiplication is associative and noncommutative. Both cubic examples use left coefficients.

```math
\dot q=A+Bq+C(qq)+D((qq)q),\qquad A,B,C,D\in\mathbb H.
```

The source uses `A+B*q+C*(q*q)+D*((q*q)*q)` to make the order explicit. Moving a coefficient from the left to the right can change the ODE. The symbolic scripts differentiate exact expressions and require `symzero(...) == "proved"` for each Hamilton component. Their exact checks and stated domain conditions are independent of the numerical trajectory comparisons.

All three scripts select the implicit backward differentiation formula (BDF) method in CVODES with `method="bdf"` and `jacobian="analytic"`. Studio uses forward-mode automatic differentiation to generate the real $4\times4$ state Jacobian in Hamilton coordinates. Each script checks `odestats` to confirm that the solver requested the generated Jacobian at both tolerance settings.

Each run returns 241 equally spaced samples over one reference period, including both endpoints. The standard relative and absolute tolerances are $(10^{-9},10^{-11})$. The tighter pair is $(10^{-12},10^{-14})$. The solver chooses its internal steps adaptively.

## State Jacobian checks

For each model, the symbolic script uses `symjacobian` to differentiate the four real components of the vector field. It compares the resulting columns with an independently derived directional derivative in the directions $1,i,j,k$. Each of the 16 differences must give `"proved"` with `symzero`. The sine script handles the real axis separately.

The numerical scripts call `jacobian` on the declared native ODE at independent reference states $Q(mT/24)$ for $m=0,\ldots,23$. This gives 384 entry comparisons per orbit. The table reports the largest absolute difference on the tested Windows build. The scripts require every absolute entry difference to be below $10^{-12}$. These calls are separate from the solver statistics.

| Model | Reference states | Largest absolute entry difference | Per-state results |
| --- | ---: | ---: | --- |
| Trigonometric cubic | 24 | $2.78\times10^{-15}$ | [CSV](trigonometric-jacobian.csv) |
| Elliptic cubic | 24 | $7.11\times10^{-15}$ | [CSV](elliptic-jacobian.csv) |
| Quaternion sine | 24 | $1.78\times10^{-15}$ | [Group 0](sine-jacobian-0.csv) · [Group 1](sine-jacobian-1.csv) · [Group 2](sine-jacobian-2.csv) |

## Trigonometric cubic

The coefficients and initial state are exact rationals.

```math
A=\frac{3025-3035i-453j+821k}{180},\qquad B=\frac{530+830i+402j+436k}{180}.
```

```math
C=\frac{140-220i-36j+52k}{180},\qquad D=\frac{40+40i+24j+32k}{180},\qquad q(0)=\frac{11}{3}i+\frac{8}{15}j-\frac{37}{30}k.
```

With $h=2+\cos t-\sin t$, the closed form is

```math
X=\frac72+\frac1{2h},\qquad Y=\sin t-\frac12-\frac1{2h},\qquad Z=-\cos t-\frac{\cos t+\sin t}{2h}.
```

```math
Q(t)=Xi+\frac{3Y-4Z}{5}j+\frac{4Y+3Z}{5}k.
```

The verifier defines $Q(t)$ directly and proves the four residual components and the initial state exactly. The unit-circle bound gives $h\ge 2-\sqrt2>0$ for all real $t$. Exact angle addition gives periodicity, including the points at odd multiples of $\pi$. A return to $Q(0)$ fixes $h=3$ from the $i$ component. The inverse rotation recovers $Y$ from the $j,k$ components, so $X+Y-3=\sin t=0$ and $\cos t=1$ at a return. The least positive period is $2\pi$. Swapping the order of the $B$ term produces an exact nonzero witness in the $i$ component at $t=0$.

### Checking the Jacobian

For the trigonometric cubic, the product rule gives the derivative of the vector field in a quaternion direction $v$.

```math
\mathrm{D}F(q)[v]=Bv+C(vq+qv)+D\bigl((vq+qv)q+(qq)v\bigr).
```

The [symbolic verifier](01-cubic-trigonometric-symbolic-verification.p) differentiates the four real components of $F$ with `symjacobian`. It proves that all 16 entries agree with the ordered product rule for arbitrary $q$, including states with a nonzero real component.

The [numerical script](01-cubic-trigonometric.p) uses the closed form at $t=m\pi/12$ for the [24 checks](trigonometric-jacobian.csv).

[![Four panels showing the imaginary orbit, the four quaternion coefficients, and the numerical errors over one period](figures/quaternion-cubic-trigonometric.png)](figures/quaternion-cubic-trigonometric.png)

The trigonometric figure shows the imaginary orbit in (a), the Hamilton components against exact-reference circles in (b) and (c), and the two tolerance runs' Euclidean errors on a logarithmic scale in (d).

## Elliptic cubic

The numerical benchmark integrates this Hamilton cubic. [Numerical script](02-cubic-elliptic.p)

```math
\dot q=(-24i-10j)+26i\,q-3i\,(q^2)+i\bigl((q^2)q\bigr).
```

To define the exact reference, set

```math
a=\frac{1-\sqrt{26}}{25},\qquad b=\frac18,\qquad c=\frac{1+\sqrt{26}}{25}.
```

```math
L=c-a,\qquad d=c-b,\qquad m=\frac{d}{L},\qquad \omega=\sqrt{50L}.
```

For real amplitude $\phi$, put $s=\sin\phi$, $e=\cos\phi$, $n=\sqrt{1-ms^2}$, and $r=c-ds^2$. The quaternion curve and the physical time map are

```math
Q(\phi)=1+x+yi+zj+wk,\qquad \frac{dt}{d\phi}=\frac{r}{\omega n},\qquad t(0)=0,\qquad q(t)=Q(\phi(t)).
```

```math
x=-\frac{5\sqrt{dL}\,sn}{2r},\qquad
y=\frac{\sqrt{2d}(1+r)e}{r},\qquad
z=-\frac{d\sqrt{2L}\,sen}{r},\qquad
w=\frac{3r-1}{10r}.
```

The positive square roots apply throughout. Since $a<0<b<c$, we have $0<d<L$, so $0<m<1$. Also $r\ge b>0$, $n^2\ge 1-m>0$, and $\omega>0$. These bounds give a strictly increasing time map with a differentiable inverse. At $\phi=0$, the exact initial state is

```math
q(0)=1+\frac{\sqrt{2d}(1+c)}{c}i+\frac{3c-1}{10c}k.
```

The symbolic verifier differentiates the original $Q(\phi)$ and uses $d\phi/dt=\omega n/r$ to check the four Hamilton components of this identity. [Symbolic verification script](02-cubic-elliptic-symbolic-verification.p)

```math
\frac{\omega n}{r}\frac{dQ}{d\phi}-\left((-24i-10j)+26iQ-3i(Q^2)+i\bigl((Q^2)Q\bigr)\right)=0.
```

It requires each residual, initial-state and full-turn closure component to report `proved`. Replacing the $-24i$ term by $24i$ gives an exact $i$-component residual of $-48$ at $\phi=0$, so the altered zero claim reports `disproved`.

The curve and the time derivative repeat after an amplitude increment of $2\pi$. For a return to the initial state the $k$ coordinate requires $r=c$, hence $s=0$. At the half-turn $\phi=\pi$, the $i$ coordinate has the opposite sign to its nonzero initial value. The verifier checks that sign and the full-turn closure, so the least positive return occurs at $\phi=2\pi$. The corresponding physical period is

```math
T=\int_0^{2\pi}\frac{c-d\sin^2\phi}{\omega\sqrt{1-m\sin^2\phi}}\,d\phi
 =\frac{4[aK(m)+LE(m)]}{\omega}\approx0.27537051156579965.
```

Here $K(m)$ and $E(m)$ are the complete Legendre integrals of the first and second kinds, both written with **parameter** $m$. The exact integral expression follows from $r=a+Ln^2$ and the four equal quarter-period integrals. The decimal is its numerical evaluation. Boost.Math expects the **modulus** $k=\sqrt m$.

### Elliptic Jacobian

The [verification script](02-cubic-elliptic-symbolic-verification.p) applies the [ordered product rule](#checking-the-jacobian) with $B=26i$, $C=-3i$ and $D=i$. The state $q$ is arbitrary. This checks the derivative with respect to the four state coordinates independently of the change of time variable in the trajectory proof.

The [numerical script](02-cubic-elliptic.p) takes every tenth row of the independent table, starting at the initial state and omitting the repeated endpoint. The [24 states](elliptic-jacobian.csv) are equally spaced in physical time. The corresponding amplitude increments vary.

### Independent reference

The C++ generator evaluates the elliptic time map in 70-decimal-digit arithmetic and inverts it with bracketed Newton iteration at 241 uniformly spaced physical times including both endpoints. It checks the time map by composite Gauss–Legendre quadrature and compares the analytical derivative with the Hamilton vector field. The documented Windows run found maximum time inversion and quadrature differences of $1.210\times10^{-60}$ and $3.645\times10^{-52}$, and an analytical derivative residual of $4.064\times10^{-75}$. The CSV stores 25 significant digits in five columns, for time and $(q_0,q_i,q_j,q_k)$. Its measured binary64 reference error at the stored times is $1.820\times10^{-15}$ in the four-component norm. [C++ generator](reference/generate-elliptic-reference.cpp) · [Reference CSV](reference/elliptic-reference.csv) · [Reference notes](reference/elliptic-reference.md)

To regenerate for comparison, use a writable copy and run these PowerShell commands from its `reference/` directory with a C++20 compiler and Boost headers. The alternate output name preserves the supplied CSV.

```powershell
g++ -std=c++20 -O2 generate-elliptic-reference.cpp -o generate-elliptic-reference.exe
.\generate-elliptic-reference.exe elliptic-reference-check.csv
```

![Four panels showing the imaginary-coordinate elliptic orbit, pairs of Hamilton coordinate time series with analytical reference markers, and logarithmic Euclidean errors for two solver tolerances](figures/quaternion-cubic-elliptic.png)

Panel (a) shows the imaginary-coordinate projection of the tighter run. Panels (b) and (c) compare the tighter solver traces for $(q_0,q_i)$ and $(q_j,q_k)$ with analytical reference circles. Panel (d) adds $10^{-16}$ to the four-component Euclidean errors of both runs before taking the base-ten logarithm.

## Quaternion sine ODE

This supplementary benchmark uses the rotated Hamilton basis and the ordered equation

```math
I=\frac{i+j+k}{\sqrt{3}},\qquad J=\frac{i-j}{\sqrt{2}},\qquad K=IJ,\qquad
\dot q=I\bigl(-\pi+q+(\sin q)q\bigr),\qquad q(0)=x_0+RJ.
```

The numerical run uses $x_0\approx 1.2861350793729496$ and $R\approx 1.8266048704138074$. The quaternion sine is defined by the convergent power series in powers of $q$. Write $q=x+h$, where $h=yI+uJ+vK$ and $r^2=y^2+u^2+v^2$. Since $h^2=-r^2$, the even and odd powers give

```math
\sin q=\alpha+\beta h,\qquad
\alpha=\sin x\cosh r,\qquad \beta=\cos x\frac{\sinh r}{r}.
```

At $r=0$ the ratio has limit one, so $\beta=\cos x$ there. Expanding the ordered right-hand side gives the real system

```math
F=-\pi+x+x\alpha-r^2\beta,\qquad G=1+\alpha+x\beta,\qquad
\dot x=-Gy,\quad \dot y=F,\quad \dot u=-Gv,\quad \dot v=Gu.
```

The last two equations give $d(u^2+v^2)/dt=0$. For $R>0$ set $u=R\cos\theta$ and $v=R\sin\theta$, with $\theta(0)=0$. Then $\dot\theta=G$ and $r^2=y^2+R^2$.

### Sine Jacobian

Write $S(q)=\sin q$ and $f(q)=I(-\pi+q+S(q)q)$. The [verification script](03-quaternion-sine-symbolic-verification.p) differentiates the coordinate expression for $f$ in the original Hamilton basis. To check it independently, let $d=\delta x+w$ with $w$ purely imaginary. For $r>0$ the change in radius is $\delta r=\langle h,w\rangle/r$. With $c=\sinh(r)/r$, the two scalar kernels above give

```math
\begin{aligned}
\delta\alpha &= \cos x\cosh r\,\delta x + \sin x\sinh r\,\delta r,\\
\delta\beta &= -\sin x\,c\,\delta x + \cos x\,\frac{\cosh r-c}{r}\,\delta r,\\
\mathrm{D}S(q)[d] &= \delta\alpha + \delta\beta\,h+\beta w,\\
\mathrm{D}f(q)[d] &= I\bigl(d+\mathrm{D}S(q)[d]\,q+S(q)d\bigr).
\end{aligned}
```

The order matters because $d$ and $q$ need not commute. On the real axis the script differentiates the restrictions to $x+s$ and $x+se$ for $e=i,j,k$ at $s=0$. It proves all four columns of $\mathrm{D}f(x)[d]=(1+\sin x+x\cos x)\,I d$ without dividing by $r$.

The [numerical script](03-quaternion-sine.p) checks eight interleaved orbit samples per run to stay within Studio's operation limit. Set `jacobian_group` to 0 (default), 1 or 2 and use **Run File** for each group. Group $g$ covers $m=g,g+3,\ldots,g+21$. Each group writes its own CSV and checks one additional real state. Groups 0, 1 and 2 use $x=0.75$, $0$ and $-1.25$, respectively. The maximum absolute difference across those 48 extra entries was $2.22\times10^{-16}$.

### Independent quadrature reference

Set $\zeta=x+\iota r$, where $\iota$ is the ordinary complex unit, and let $P(\zeta)=-\pi+\zeta+\zeta\sin\zeta$. Along the reduced system, $\dot\zeta=(\iota y/r)P(\zeta)$. The real part of a local primitive of $1/P$ is therefore constant wherever $P$ is nonzero. The generator computes the upper branch $y=Y(x)>0$ of a connected oval on this level, between its intersections $x_-$ and $x_+$ with $y=0$. The initial value uses $x_0=x_+$.

On the computed upper branch with $G>0$, the physical time and phase from the right turning point are

```math
U(x)=\int_x^{x_+}\frac{d\xi}{G(\xi,Y(\xi))Y(\xi)},\qquad
V(x)=\int_x^{x_+}\frac{d\xi}{Y(\xi)}.
```

The generator inverts $U$ to find $x$ at each output time, and evaluates $V$ to obtain $\theta$. On the lower half it reflects $y$ to $-Y(x)$, uses $t=T_m-U(x)$ and sets $\theta=\Delta\theta-V(x)$. One circuit of the projected oval takes $T_m=2U(x_-)$ and advances the angle by $\Delta\theta=2V(x_-)$. The numerical root finder varies $R$ to match a phase advance of $4\pi/3$ per circuit. If that condition holds, the full quaternion returns after three circuits, when the accumulated angle is $4\pi$. The computed values are $T_m\approx0.89487857951311078$ and $T=3T_m\approx2.6846357385393325$.

The reference generator uses a Taylor expansion of the local primitive and a cosine substitution to regularise the Gauss–Legendre quadratures at the turning points. It compares expansion degrees 20 and 32 and quadrature orders 48 and 80. It rejects a maximum state refinement gap or time refinement gap above $2\times10^{-12}$, a maximum normalised return-coordinate error above $8\times10^{-14}$, or a discrepancy above $3\times10^{-11}$ in a separate Dormand–Prince integration of the four Hamilton coordinates. The reproduced run gave state and time refinement gaps of $3.36\times10^{-15}$ and $1.33\times10^{-15}$ and a maximum Euclidean discrepancy of $4.44\times10^{-14}$ against the finer independent integration. The estimated reference uncertainty is about $10^{-13}$. The CSV records 241 uniformly spaced samples in the order $t,q_0,q_i,q_j,q_k$. [Python generator](reference/generate-quaternion-sine-reference.py) · [Reference CSV](reference/quaternion-sine-reference.csv)

To regenerate the table, use Python 3.10 or later with NumPy. Copy `generate-quaternion-sine-reference.py` from `reference/` to a writable scratch directory, then run `python generate-quaternion-sine-reference.py` there. The script writes the CSV beside the generator and replaces any file of the same name there.

### Symbolic evidence and numerical comparison

The symbolic verifier checks the rotated basis, the sine decomposition and its real-axis continuation, the four Hamilton components of the ordered vector field, the initial-state form for formal $x_0$ and $R$, and the quadratic invariant. It also checks the angular-rate identity for $R>0$ and the two quadrature derivatives on a regular upper branch where $Y>0$ and $G\ne0$. Reversing the multiplication order of $I$ gives an exact nonzero witness. `PASS EXACT quaternion sine` applies to these symbolic identities. The tuned initial values, the phase resonance and the three-circuit closure have numerical evidence. A global proof of the branch or of nonvanishing $P$ over the orbit remains open in this example. [Symbolic verifier](03-quaternion-sine-symbolic-verification.p)

![Four-panel quaternion sine benchmark showing normalised meridian returns, coordinate comparisons and trajectory errors](figures/quaternion-sine.png)

Panel (a) marks the normalised coordinates $u/R$ and $v/R$ at successive projected circuits in the plane spanned by $J$ and $K$. Panels (b) and (c) compare the tighter Studio run with quadrature samples in all four Hamilton components. Panel (d) plots the base-ten logarithm of the Euclidean trajectory error for both tolerance pairs, with a $10^{-16}$ floor term. [Numerical script](03-quaternion-sine.p)

## Numerical results

The table reports measurements from the Windows build of Studio. **Maximum error** is the largest Euclidean distance between the numerical quaternion and the independent reference at the 241 output times. **Closure error** is the distance from the final numerical state to the initial quaternion. The Jacobian counts come from `odestats`.

| Benchmark | Tolerances | Maximum error | Closure error | Jacobian calls |
| --- | --- | ---: | ---: | ---: |
| Trigonometric cubic | Standard | $3.44956\times10^{-7}$ | $2.17381\times10^{-7}$ | 7 |
| Trigonometric cubic | Tighter | $2.47053\times10^{-9}$ | $2.47053\times10^{-9}$ | 19 |
| Elliptic cubic | Standard | $1.78443\times10^{-7}$ | $6.50709\times10^{-8}$ | 11 |
| Elliptic cubic | Tighter | $6.33591\times10^{-10}$ | $2.48206\times10^{-10}$ | 32 |
| Quaternion sine | Standard | $8.05961\times10^{-7}$ | $8.05961\times10^{-7}$ | 8 |
| Quaternion sine | Tighter | $4.56038\times10^{-9}$ | $4.56038\times10^{-9}$ | 22 |

The reference periods were $2\pi$ for the trigonometric cubic, approximately $0.27537051156579965$ for the elliptic cubic and $2.6846357385393325$ for the sine problem. Panel (d) of each figure adds $10^{-16}$ to the error before taking its logarithm. The table uses the unmodified errors.

The trigonometric reference is purely imaginary. The maximum absolute real component of the numerical solution fell from $6.27336\times10^{-8}$ to $1.79339\times10^{-10}$ as the tolerances tightened. For the tighter sine run, the normalised coordinates $(u/R,v/R)$ at the initial state and the three meridian returns agreed with the expected values to within $2.47\times10^{-9}$ per coordinate.

[Back to the paper projects](../README.md)
