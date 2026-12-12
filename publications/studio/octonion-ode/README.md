# Octonion ODEs with Two Multiplication Groupings

Changing parentheses in an octonion product can change the whole trajectory. This example uses the same initial value and two native ODE callbacks to show how the two groupings produce opposite rotations in the $(e_3,e_6)$ plane.

[![The sixth coefficient follows a positive sine for left grouping and a negative sine for right grouping. Solver markers lie on the exact curves.](figures/octonion-bracketing.png)](figures/octonion-bracketing.png)

*The solid curve and circles show left grouping. The dashed curve and diamonds show right grouping. Curves are exact and markers show Studio values at the tighter tolerances.*

## Run the example

1. Keep the project folder together in a writable location and open [octonion-ode.pprj](octonion-ode.pprj) in Pentarnion Studio v1.0.0.
2. Select [octonion-bracketing-ode.p](octonion-bracketing-ode.p) and choose **Run File**. The script selects Studio's built-in octonion algebra, runs both groupings at both tolerance settings, and regenerates the figure and error CSV.

## Model and exact solution

Starting from $x_L(0)=x_R(0)=e_3$, the native callbacks evaluate

```math
\frac{dx_L}{dt}=(e_1 x_L)e_4,\qquad
\frac{dx_R}{dt}=e_1(x_R e_4).
```

In Studio's basis, left grouping sends $e_3$ to $e_6$ and $e_6$ to $-e_3$. Right grouping reverses both signs. This gives the exact solutions

```math
x_L(t)=\cos(t)e_3+\sin(t)e_6,\qquad
x_R(t)=\cos(t)e_3-\sin(t)e_6.
```

The plotted coefficient $x_6$ reaches $+1$ for left grouping and $-1$ for right grouping at $t=\pi/2$. Both solutions return to $e_3$ at $t=2\pi$.

## Reference results

The script uses adaptive explicit Runge–Kutta through `odesolve` and compares results at 241 equally spaced output times from $0$ to $2\pi$. Maximum error is the largest Euclidean error across those times using all eight coefficients. Return error is the Euclidean distance from the final state to $e_3$.

| Grouping | Relative tolerance | Absolute tolerance | $x_6(\pi/2)$ | Maximum error | Return error |
| --- | ---: | ---: | ---: | ---: | ---: |
| Left | 10⁻⁹ | 10⁻¹¹ | +0.999999999449 | 2.880 × 10⁻⁹ | 2.219 × 10⁻⁹ |
| Right | 10⁻⁹ | 10⁻¹¹ | −0.999999999449 | 2.880 × 10⁻⁹ | 2.219 × 10⁻⁹ |
| Left | 10⁻¹² | 10⁻¹⁴ | +0.999999999999 | 2.842 × 10⁻¹² | 2.348 × 10⁻¹² |
| Right | 10⁻¹² | 10⁻¹⁴ | −0.999999999999 | 2.842 × 10⁻¹² | 2.348 × 10⁻¹² |

The script checks the sign and magnitude at a quarter period, the error against the exact solution, and the return to the initial state. It also checks that tighter tolerances reduce the maximum error for each grouping.

## Outputs

- [Paper figure](figures/octonion-bracketing.png) compares the two solutions for $x_6(t)$.
- [Error CSV](octonion-errors.csv) records the results of all four runs.
